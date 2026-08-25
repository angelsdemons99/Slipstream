#include "../include/csv_reader.hpp"
#include "../include/oe_replay.hpp"
#include "../include/protocol.hpp"
#include "../include/tcp_frame_session.hpp"

#include <chrono>
#include <iostream>
#include <thread>

namespace {

constexpr std::uint64_t kReplayBaseTsNs = 1'725'000'000'000'000'000ULL;

std::optional<NewOrder> wait_for_new_order(TcpFrameSession& session)
{
  while (!session.is_closed() && !session.has_parser_error())
  {
    const auto frame = session.try_recv_frame();
    if (!frame)
    {
      if (session.is_closed() || session.has_parser_error())
      {
        return std::nullopt;
      }
      continue;
    }

    if (frame->header.msg_type != kMsgNewOrder)
    {
      continue;
    }

    return decode_new_order(frame->body);
  }

  return std::nullopt;
}

}  // namespace

int run_oe_replay(const OeClientOptions& options, OeReplayStats* stats)
{
  OeReplayStats local_stats{};
  OeReplayStats& out = stats ? *stats : local_stats;

  const auto trades = load_trades_from_csv(options.csv_path, options.symbol_filter);
  if (trades.empty())
  {
    std::cerr << "No trade rows loaded from " << options.csv_path << '\n';
    return 1;
  }

  std::optional<TcpSocket> socket = TcpSocket::connect_to(options.host.c_str(), options.port);
  if (!socket)
  {
    std::cerr << "Failed to connect to " << options.host << ':' << options.port << '\n';
    return 1;
  }

  TcpFrameSession session(std::move(*socket));
  std::cout << "OE client connected. Replaying " << trades.size() << " trades.\n";

  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t first_ms = trades.front().ms_since_midnight;
  std::int64_t next_trade_id = 1;

  for (const CsvTradeRow& row : trades)
  {
    if (options.max_trades && out.trades_sent >= *options.max_trades)
    {
      break;
    }

    const auto deadline = start + std::chrono::milliseconds(row.ms_since_midnight - first_ms);
    std::this_thread::sleep_until(deadline);

    const Trade trade = csv_row_to_trade(row, kReplayBaseTsNs, next_trade_id++);
    const Frame frame{
      {kTradeBodySize, kMsgTrade, 1},
      encode_trade(trade),
    };

    if (!session.send_frame(frame))
    {
      std::cerr << "Failed to send trade frame.\n";
      return 1;
    }

    ++out.trades_sent;

    const auto new_order = wait_for_new_order(session);
    if (!new_order)
    {
      std::cerr << "Failed to receive NewOrder for trade id " << trade.id << '\n';
      return 1;
    }

    ++out.new_orders_received;
    if (new_order->status == 'A')
    {
      ++out.accepts;
      std::cout << "Trade " << trade.id << " ACCEPTED\n";
    }
    else
    {
      ++out.rejects;
      std::cout << "Trade " << trade.id << " REJECTED\n";
    }
  }

  std::cout << "OE client finished replay. Sent " << out.trades_sent << " trades.\n";
  return 0;
}
