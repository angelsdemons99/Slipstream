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
  const auto quotes = load_quotes_from_csv(options.csv_path, options.symbol_filter);
  if (quotes.empty())
  {
    std::cerr << "No quote rows loaded from " << options.csv_path << '\n';
    return 1;
  }

  std::optional<TcpSocket> socket = TcpSocket::connect_to(options.host.c_str(), options.port);
  if (!socket)
  {
    std::cerr << "Failed to connect to " << options.host << ':' << options.port << '\n';
    return 1;
  }

  std::cout << "MD client connected. Replaying " << quotes.size() << " quotes.\n";

  const auto start = std::chrono::steady_clock::now();
  const std::uint64_t first_ms = quotes.front().ms_since_midnight;

  std::size_t sent = 0;
  for (const CsvQuoteRow& row : quotes)
  {
    if (options.max_quotes && sent >= *options.max_quotes)
    {
      break;
    }

    const auto deadline = start + std::chrono::milliseconds(row.ms_since_midnight - first_ms);
    std::this_thread::sleep_until(deadline);

    const Quote quote = csv_row_to_quote(row, kReplayBaseTsNs);
    const Frame frame{
      {kQuoteBodySize, kMsgQuote, 1},
      encode_quote(quote),
    };

    const auto encoded = encode_frame(frame);
    if (!encoded || !send_all(*socket, encoded->data(), encoded->size()))
    {
      std::cerr << "Failed to send quote frame.\n";
      return 1;
    }

    ++sent;
  }

  socket->close();
  std::cout << "MD client finished replay. Sent " << sent << " quotes.\n";
  return 0;
}
