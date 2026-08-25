#include "../include/csv_reader.hpp"
#include "../include/md_replay.hpp"
#include "../include/protocol.hpp"
#include "../include/socket.hpp"

#include <chrono>
#include <iostream>
#include <thread>

namespace {

constexpr std::uint64_t kReplayBaseTsNs = 1'725'000'000'000'000'000ULL;

bool send_all(TcpSocket& socket, const std::uint8_t* data, const std::size_t size)
{
  std::size_t sent_total = 0;
  while (sent_total < size)
  {
    const int sent = socket.send_bytes(data + sent_total, size - sent_total);
    if (sent <= 0)
    {
      return false;
    }
    sent_total += static_cast<std::size_t>(sent);
  }
  return true;
}

}  // namespace

int run_md_replay(const MdClientOptions& options)
{
  const auto events = load_md_events_from_csv(options.csv_path, options.symbol_filter);
  if (events.empty())
  {
    std::cerr << "No MD events loaded from " << options.csv_path << '\n';
    return 1;
  }

  std::optional<TcpSocket> socket = TcpSocket::connect_to(options.host.c_str(), options.port);
  if (!socket)
  {
    std::cerr << "Failed to connect to " << options.host << ':' << options.port << '\n';
    return 1;
  }

  std::size_t quote_count = 0;
  std::size_t trade_count = 0;
  for (const CsvMdEvent& event : events)
  {
    if (event.type == CsvMdEventType::Quote)
    {
      ++quote_count;
    }
    else
    {
      ++trade_count;
    }
  }

  std::cout << "MD client connected. Replaying " << events.size() << " events ("
            << quote_count << " quotes, " << trade_count << " market trades).\n";

  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t first_ms = events.front().ms_since_midnight;

  std::size_t sent = 0;
  std::int64_t next_trade_id = 1;
  for (const CsvMdEvent& event : events)
  {
    if (options.max_events && sent >= *options.max_events)
    {
      break;
    }

    const auto deadline = start + std::chrono::milliseconds(event.ms_since_midnight - first_ms);
    std::this_thread::sleep_until(deadline);

    Frame frame{};
    if (event.type == CsvMdEventType::Quote)
    {
      const Quote quote = csv_row_to_quote(event.quote, kReplayBaseTsNs);
      frame = Frame{{kQuoteBodySize, kMsgQuote, 1}, encode_quote(quote)};
    }
    else
    {
      const Trade trade = csv_row_to_trade(event.trade, kReplayBaseTsNs, next_trade_id++);
      frame = Frame{{kTradeBodySize, kMsgTrade, 1}, encode_trade(trade)};
    }

    const auto encoded = encode_frame(frame);
    if (!encoded || !send_all(*socket, encoded->data(), encoded->size()))
    {
      std::cerr << "Failed to send MD frame.\n";
      return 1;
    }

    ++sent;
  }

  socket->close();
  std::cout << "MD client finished replay. Sent " << sent << " events.\n";
  return 0;
}
