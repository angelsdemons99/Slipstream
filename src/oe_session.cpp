#include "../include/oe_session.hpp"

#include "../include/protocol.hpp"

#include <chrono>
#include <cstring>

namespace {

constexpr auto kOeStalenessInterval = std::chrono::seconds(5);

bool symbol_matches_filter(const char symbol[12], const std::string& symbol_filter)
{
  char expected[12]{};
  const std::size_t copy_len = symbol_filter.size() < 12 ? symbol_filter.size() : 12;
  std::memcpy(expected, symbol_filter.data(), copy_len);
  return std::strncmp(symbol, expected, 12) == 0;
}

void send_heartbeat(TcpFrameSession& session, OeServerStats& stats)
{
  const Heartbeat heartbeat{static_cast<std::uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now().time_since_epoch())
      .count())};

  const Frame frame{
    {kHeartbeatBodySize, kMsgHeartbeat, 1},
    encode_heartbeat(heartbeat),
  };

  if (session.send_frame(frame))
  {
    ++stats.heartbeats_sent;
  }
}

}  // namespace

OeServerStats serve_oe_session(
  TcpFrameSession& session,
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster)
{
  OeServerStats stats{};
  broadcaster.set_oe_session(&session);
  auto last_activity = std::chrono::steady_clock::now();

  while (!session.is_closed() && !session.has_parser_error() && !control.shutdown.load())
  {
    const auto frame = session.try_recv_frame();
    if (!frame)
    {
      if (session.is_closed() || session.has_parser_error())
      {
        break;
      }

      const auto now = std::chrono::steady_clock::now();
      if (now - last_activity >= kOeStalenessInterval)
      {
        send_heartbeat(session, stats);
        last_activity = now;
      }
      continue;
    }

    last_activity = std::chrono::steady_clock::now();

    if (frame->header.msg_type != kMsgTrade)
    {
      ++stats.ignored_messages;
      continue;
    }

    const auto trade = decode_trade(frame->body);
    if (!trade)
    {
      ++stats.ignored_messages;
      continue;
    }

    if (!symbol_matches_filter(trade->symbol, engine.symbol()))
    {
      ++stats.symbol_mismatches;
      continue;
    }

    ++stats.trades_received;

    const auto recv_time = std::chrono::steady_clock::now();
    const NewOrder new_order = engine.evaluate_firm_trade(*trade);
    const auto send_time = std::chrono::steady_clock::now();
    engine.record_tick_to_order_latency(static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(send_time - recv_time).count()));

    const Frame response{
      {static_cast<std::uint16_t>(kNewOrderBodySize), kMsgNewOrder, 1},
      encode_new_order(new_order),
    };

    if (session.send_frame(response))
    {
      ++stats.new_orders_sent;
      if (new_order.status == 'A')
      {
        ++stats.accepts;
      }
      else
      {
        ++stats.rejects;
      }
    }
  }

  broadcaster.clear_oe_session();
  return stats;
}
