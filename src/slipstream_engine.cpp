#include "../include/slipstream_engine.hpp"

#include "../include/fixed_point.hpp"

#include <cstring>
#include <iostream>

namespace {

bool symbol_matches_filter(const char symbol[12], const std::string& expected)
{
  char padded[12]{};
  const std::size_t copy_len = expected.size() < 12 ? expected.size() : 12;
  std::memcpy(padded, expected.data(), copy_len);
  return std::strncmp(symbol, padded, 12) == 0;
}

char trade_side_from_aggressor(const char aggressor)
{
  if (aggressor == 'B' || aggressor == 'S')
  {
    return aggressor;
  }
  return '?';
}

std::uint64_t participation_cap_scaled(const double cap)
{
  return static_cast<std::uint64_t>(cap * 100'000.0 + 0.5);
}

std::uint64_t band_deci_bps_scaled(const double band_bps)
{
  return static_cast<std::uint64_t>(band_bps * 10.0 + 0.5);
}

}  // namespace

SlipstreamEngine::SlipstreamEngine(SlipstreamConfig config)
  : config_(std::move(config))
  , vwap_(config_.vwap_window_ms * 1'000'000ULL)
{
}

void SlipstreamEngine::on_quote(const Quote& quote)
{
  std::lock_guard lock(mutex_);
  if (!symbol_matches(quote.symbol))
  {
    return;
  }

  if (first_event_ts_ns_ == 0)
  {
    first_event_ts_ns_ = quote.ts_ns;
  }

  book_.update(quote);
  ++quote_count_;
  vwap_.evict_through(quote.ts_ns);
}

void SlipstreamEngine::on_market_trade(const Trade& trade)
{
  std::lock_guard lock(mutex_);
  if (!symbol_matches(trade.symbol))
  {
    return;
  }

  if (first_event_ts_ns_ == 0)
  {
    first_event_ts_ns_ = trade.ts_ns;
  }

  vwap_.evict_through(trade.ts_ns);
  vwap_.add_print(trade.ts_ns, trade.px, trade.qty);
  market_qty_ += trade.qty;
}

NewOrder SlipstreamEngine::evaluate_firm_trade(const Trade& trade)
{
  std::lock_guard lock(mutex_);

  NewOrder order{};
  order.client_order_id = next_client_order_id_++;
  std::memcpy(order.symbol, trade.symbol, 12);
  order.ts_ns = trade.ts_ns;
  order.trade_id = trade.id;
  order.side = trade_side_from_aggressor(trade.aggressor);
  order.qty = trade.qty;
  order.limit_px = trade.px;
  order.status = evaluate_rules(trade);

  if (first_event_ts_ns_ == 0)
  {
    first_event_ts_ns_ = trade.ts_ns;
  }

  vwap_.evict_through(trade.ts_ns);

  if (order.status == 'A')
  {
    executed_qty_ += trade.qty;
    executed_px_qty_ += static_cast<__int128>(trade.px) * trade.qty;
  }

  return order;
}

void SlipstreamEngine::record_tick_to_order_latency(const std::uint64_t latency_ns)
{
  std::lock_guard lock(mutex_);
  latency_.record(latency_ns);
}

void SlipstreamEngine::set_halted(const bool halted)
{
  std::lock_guard lock(mutex_);
  halted_ = halted;
}

bool SlipstreamEngine::is_halted() const
{
  std::lock_guard lock(mutex_);
  return halted_;
}

ExecutionReport SlipstreamEngine::build_report() const
{
  std::lock_guard lock(mutex_);

  ExecutionReport report{};
  report.symbol = config_.symbol;
  report.market_qty = market_qty_;
  report.executed_qty = executed_qty_;
  report.participation_cap_pct = config_.participation_cap * 100.0;

  if (executed_qty_ > 0)
  {
    report.avg_fill_px = static_cast<std::int64_t>((executed_px_qty_ + executed_qty_ / 2) / executed_qty_);
  }

  if (const auto session_vwap = vwap_.vwap_px())
  {
    report.session_vwap_px = *session_vwap;
    if (executed_qty_ > 0 && *session_vwap != 0)
    {
      const double avg = fixed_to_double(report.avg_fill_px);
      const double session = fixed_to_double(*session_vwap);
      report.slippage_bps = ((avg - session) / session) * 10'000.0;
    }
  }

  if (market_qty_ > 0)
  {
    report.participation_pct = (static_cast<double>(executed_qty_) / static_cast<double>(market_qty_)) * 100.0;
  }

  report.tick_to_order_p50_ns = latency_.percentile(0.50);
  report.tick_to_order_p99_ns = latency_.percentile(0.99);
  report.tick_to_order_p999_ns = latency_.percentile(0.999);

  return report;
}

const std::string& SlipstreamEngine::symbol() const
{
  return config_.symbol;
}

std::uint64_t SlipstreamEngine::quote_count() const
{
  std::lock_guard lock(mutex_);
  return quote_count_;
}

bool SlipstreamEngine::warmed_up(const std::uint64_t now_ns) const
{
  std::lock_guard lock(mutex_);
  return passes_warmup(now_ns);
}

bool SlipstreamEngine::symbol_matches(const char symbol[12]) const
{
  return symbol_matches_filter(symbol, config_.symbol);
}

bool SlipstreamEngine::passes_warmup(const std::uint64_t now_ns) const
{
  if (quote_count_ < 10 || first_event_ts_ns_ == 0)
  {
    return false;
  }

  const std::uint64_t window_ns = config_.vwap_window_ms * 1'000'000ULL;
  return now_ns >= first_event_ts_ns_ + window_ns;
}

char SlipstreamEngine::evaluate_rules(const Trade& trade) const
{
  if (halted_ || !passes_warmup(trade.ts_ns))
  {
    return 'R';
  }

  if (trade.qty > config_.max_quantity)
  {
    return 'R';
  }

  const std::uint64_t cap_scaled = participation_cap_scaled(config_.participation_cap);
  const std::uint64_t max_allowed = (market_qty_ * cap_scaled) / 100'000ULL;
  if (executed_qty_ + trade.qty > max_allowed)
  {
    return 'R';
  }

  const auto vwap_px = vwap_.vwap_px();
  if (!vwap_px || !book_.valid)
  {
    return 'R';
  }

  const std::uint64_t band_scaled = band_deci_bps_scaled(config_.band_bps);
  const __int128 v = *vwap_px;
  const __int128 band_delta = (v * static_cast<__int128>(band_scaled)) / 100'000;

  if (trade.aggressor == 'B')
  {
    const std::int64_t buy_ceiling = static_cast<std::int64_t>(v - band_delta);
    if (book_.ask_px > buy_ceiling)
    {
      return 'R';
    }
  }
  else if (trade.aggressor == 'S')
  {
    const std::int64_t sell_floor = static_cast<std::int64_t>(v + band_delta);
    if (book_.bid_px < sell_floor)
    {
      return 'R';
    }
  }
  else
  {
    return 'R';
  }

  return 'A';
}

void print_execution_report(const ExecutionReport& report)
{
  const double executed_pct = report.market_qty == 0
    ? 0.0
    : (static_cast<double>(report.executed_qty) / static_cast<double>(report.market_qty)) * 100.0;

  const char* slippage_label = report.slippage_bps <= 0.0 ? "favorable" : "unfavorable";

  std::cout << "=== SLIPSTREAM EXECUTION REPORT ===\n";
  std::cout << "symbol " << report.symbol << '\n';
  std::cout << "market qty " << report.market_qty << '\n';
  std::cout << "executed qty " << report.executed_qty << " (" << executed_pct << "%)\n";
  std::cout << "avg fill price " << fixed_to_string(report.avg_fill_px) << '\n';
  std::cout << "session VWAP " << fixed_to_string(report.session_vwap_px) << '\n';
  std::cout << "slippage vs VWAP " << report.slippage_bps << " bps (" << slippage_label << ")\n";
  std::cout << "participation " << report.participation_pct << "% (cap "
            << report.participation_cap_pct << "%)\n";
  std::cout << "tick-to-order p50 " << (static_cast<double>(report.tick_to_order_p50_ns) / 1000.0) << " us\n";
  std::cout << "tick-to-order p99 " << (static_cast<double>(report.tick_to_order_p99_ns) / 1000.0) << " us\n";
  std::cout << "tick-to-order p99.9 " << (static_cast<double>(report.tick_to_order_p999_ns) / 1000.0) << " us\n";
}
