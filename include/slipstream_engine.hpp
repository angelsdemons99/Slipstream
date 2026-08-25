#pragma once

#include "l1_book.hpp"
#include "latency_tracker.hpp"
#include "protocol.hpp"
#include "rolling_vwap.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

struct SlipstreamConfig {
  std::string symbol;
  std::uint32_t max_quantity = 500;
  double participation_cap = 0.15;
  std::uint64_t vwap_window_ms = 30'000;
  double band_bps = 25.5;
};

struct ExecutionReport {
  std::string symbol;
  std::uint64_t market_qty = 0;
  std::uint64_t executed_qty = 0;
  std::int64_t avg_fill_px = 0;
  std::int64_t session_vwap_px = 0;
  double slippage_bps = 0.0;
  double participation_pct = 0.0;
  double participation_cap_pct = 0.0;
  std::uint64_t tick_to_order_p50_ns = 0;
  std::uint64_t tick_to_order_p99_ns = 0;
  std::uint64_t tick_to_order_p999_ns = 0;
};

class SlipstreamEngine {
public:
  explicit SlipstreamEngine(SlipstreamConfig config);

  void on_quote(const Quote& quote);
  void on_market_trade(const Trade& trade);

  NewOrder evaluate_firm_trade(const Trade& trade);
  void record_tick_to_order_latency(std::uint64_t latency_ns);

  void set_halted(bool halted);
  bool is_halted() const;

  ExecutionReport build_report() const;

  const std::string& symbol() const;

  std::uint64_t quote_count() const;
  bool warmed_up(std::uint64_t now_ns) const;

private:
  bool symbol_matches(const char symbol[12]) const;
  bool passes_warmup(std::uint64_t now_ns) const;
  char evaluate_rules(const Trade& trade) const;

  mutable std::mutex mutex_;
  SlipstreamConfig config_;
  L1Book book_;
  RollingVwap vwap_;

  std::uint64_t first_event_ts_ns_ = 0;
  std::uint64_t quote_count_ = 0;
  std::uint64_t market_qty_ = 0;
  std::uint64_t executed_qty_ = 0;
  __int128 executed_px_qty_ = 0;
  std::uint64_t next_client_order_id_ = 1;
  bool halted_ = false;

  LatencyTracker latency_;
};

void print_execution_report(const ExecutionReport& report);
