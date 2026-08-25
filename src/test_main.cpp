#include "../include/frame_parser.hpp"
#include "../include/md_replay.hpp"
#include "../include/oe_replay.hpp"
#include "../include/md_session.hpp"
#include "../include/oe_session.hpp"
#include "../include/rolling_vwap.hpp"
#include "../include/server_control.hpp"
#include "../include/slipstream_engine.hpp"
#include "../include/tcp_frame_session.hpp"
#include "../include/socket.hpp"

#include <chrono>
#include <cstring>
#include <iostream>
#include <optional>
#include <thread>
#include <vector>

namespace {

template <typename T, typename EncodeFn, typename DecodeFn, typename EqualFn>
bool test_round_trip(
  const char* name,
  std::size_t expected_size,
  const T& original,
  EncodeFn encode,
  DecodeFn decode,
  EqualFn equal)
{
  const auto encoded = encode(original);

  if (encoded.size() != expected_size)
  {
    std::cout << name << " round-trip FAIL: expected " << expected_size
              << " bytes, got " << encoded.size() << '\n';
    return false;
  }

  const auto decoded = decode(encoded);
  if (!decoded)
  {
    std::cout << name << " round-trip FAIL: decode returned nullopt\n";
    return false;
  }

  if (!equal(original, *decoded))
  {
    std::cout << name << " round-trip FAIL: decoded value does not match original\n";
    return false;
  }

  std::cout << name << " round-trip PASS\n";
  return true;
}

bool quotes_equal(const Quote& a, const Quote& b)
{
  return std::strncmp(a.symbol, b.symbol, 12) == 0
    && a.ts_ns == b.ts_ns
    && a.bid_qty == b.bid_qty
    && a.bid_px == b.bid_px
    && a.ask_qty == b.ask_qty
    && a.ask_px == b.ask_px;
}

bool trades_equal(const Trade& a, const Trade& b)
{
  return std::strncmp(a.symbol, b.symbol, 12) == 0
    && a.ts_ns == b.ts_ns
    && a.qty == b.qty
    && a.px == b.px
    && a.aggressor == b.aggressor
    && a.id == b.id;
}

bool heartbeats_equal(const Heartbeat& a, const Heartbeat& b)
{
  return a.ts_ns == b.ts_ns;
}

bool session_controls_equal(const SessionControl& a, const SessionControl& b)
{
  return a.ts_ns == b.ts_ns && a.state == b.state;
}

bool new_orders_equal(const NewOrder& a, const NewOrder& b)
{
  return a.client_order_id == b.client_order_id
    && std::strncmp(a.symbol, b.symbol, 12) == 0
    && a.status == b.status
    && a.ts_ns == b.ts_ns
    && a.trade_id == b.trade_id
    && a.side == b.side
    && a.qty == b.qty
    && a.limit_px == b.limit_px;
}

bool exec_reports_equal(const ExecReport& a, const ExecReport& b)
{
  return a.client_order_id == b.client_order_id
    && a.ts_ns == b.ts_ns
    && a.status == b.status
    && a.filled_qty == b.filled_qty
    && a.avg_px == b.avg_px
    && a.reason_code == b.reason_code;
}

Quote make_sample_quote()
{
  Quote quote{};
  std::memcpy(quote.symbol, "SYNTH1", 6);
  quote.ts_ns = 1'725'000'000'215'000'000ULL;
  quote.bid_qty = 175;
  quote.bid_px = 1'012'300;
  quote.ask_qty = 150;
  quote.ask_px = 1'012'500;
  return quote;
}

Trade make_sample_trade()
{
  Trade trade{};
  std::memcpy(trade.symbol, "SYNTH2", 6);
  trade.ts_ns = 1'725'000'000'190'000'000ULL;
  trade.qty = 65;
  trade.px = 2'485'300;
  trade.aggressor = 'B';
  trade.id = 42;
  return trade;
}

Heartbeat make_sample_heartbeat()
{
  return {1'725'000'001'000'000'000ULL};
}

SessionControl make_sample_session_control()
{
  return {1'725'000'002'000'000'000ULL, 1};
}

NewOrder make_sample_new_order()
{
  NewOrder order{};
  order.client_order_id = 7;
  std::memcpy(order.symbol, "SYNTH1", 6);
  order.status = 'A';
  order.ts_ns = 1'725'000'003'000'000'000ULL;
  order.trade_id = 42;
  order.side = 'B';
  order.qty = 65;
  order.limit_px = 1'012'500;
  return order;
}

ExecReport make_sample_exec_report()
{
  return {7, 1'725'000'004'000'000'000ULL, 1, 65, 1'012'500, 0};
}

std::optional<std::vector<std::uint8_t>> make_sample_quote_frame()
{
  Frame frame{
    {kQuoteBodySize, kMsgQuote, 1},
    encode_quote(make_sample_quote()),
  };
  return encode_frame(frame);
}

bool frames_equal(const Frame& a, const Frame& b)
{
  return a.header.body_len == b.header.body_len
    && a.header.msg_type == b.header.msg_type
    && a.header.version == b.header.version
    && a.body == b.body;
}

bool test_frame_parser_complete_frame()
{
  const auto encoded = make_sample_quote_frame();
  if (!encoded)
  {
    std::cout << "FrameParser complete frame FAIL: could not encode sample frame\n";
    return false;
  }

  FrameParser parser;
  parser.append(*encoded);
  const auto frame = parser.try_pop_frame();
  if (!frame || parser.buffered_bytes() != 0)
  {
    std::cout << "FrameParser complete frame FAIL\n";
    return false;
  }

  std::cout << "FrameParser complete frame PASS\n";
  return true;
}

bool test_frame_parser_split_reads()
{
  const auto encoded = make_sample_quote_frame();
  if (!encoded || encoded->size() < 8)
  {
    std::cout << "FrameParser split reads FAIL: could not encode sample frame\n";
    return false;
  }

  FrameParser parser;
  parser.append(encoded->data(), 3);
  if (parser.try_pop_frame())
  {
    std::cout << "FrameParser split reads FAIL: premature frame\n";
    return false;
  }

  parser.append(encoded->data() + 3, 10);
  if (parser.try_pop_frame())
  {
    std::cout << "FrameParser split reads FAIL: premature frame after second chunk\n";
    return false;
  }

  parser.append(encoded->data() + 13, encoded->size() - 13);
  const auto frame = parser.try_pop_frame();
  if (!frame || parser.buffered_bytes() != 0)
  {
    std::cout << "FrameParser split reads FAIL: missing frame after full input\n";
    return false;
  }

  std::cout << "FrameParser split reads PASS\n";
  return true;
}

bool test_frame_parser_multiple_frames()
{
  const auto encoded = make_sample_quote_frame();
  if (!encoded)
  {
    std::cout << "FrameParser multiple frames FAIL: could not encode sample frame\n";
    return false;
  }

  std::vector<std::uint8_t> back_to_back;
  back_to_back.insert(back_to_back.end(), encoded->begin(), encoded->end());
  back_to_back.insert(back_to_back.end(), encoded->begin(), encoded->end());

  FrameParser parser;
  parser.append(back_to_back);

  const auto frame_one = parser.try_pop_frame();
  const auto frame_two = parser.try_pop_frame();
  if (!frame_one || !frame_two || parser.try_pop_frame() || parser.buffered_bytes() != 0)
  {
    std::cout << "FrameParser multiple frames FAIL\n";
    return false;
  }

  if (!frames_equal(*frame_one, *frame_two))
  {
    std::cout << "FrameParser multiple frames FAIL: frames differ\n";
    return false;
  }

  std::cout << "FrameParser multiple frames PASS\n";
  return true;
}

bool test_frame_parser_invalid_body_length()
{
  FrameParser parser;
  const std::uint8_t bad_header[] = {0xFF, 0x01, kMsgQuote, 1};
  parser.append(bad_header, sizeof(bad_header));

  if (parser.try_pop_frame() || parser.error() != FrameParser::Error::InvalidBodyLength)
  {
    std::cout << "FrameParser invalid body length FAIL\n";
    return false;
  }

  std::cout << "FrameParser invalid body length PASS\n";
  return true;
}

bool test_frame_parser_truncated_frame()
{
  const auto encoded = make_sample_quote_frame();
  if (!encoded || encoded->size() <= 4)
  {
    std::cout << "FrameParser truncated frame FAIL: could not encode sample frame\n";
    return false;
  }

  FrameParser parser;
  parser.append(encoded->data(), encoded->size() - 1);
  if (parser.try_pop_frame())
  {
    std::cout << "FrameParser truncated frame FAIL: premature frame\n";
    return false;
  }

  parser.mark_eof();
  if (parser.error() != FrameParser::Error::TruncatedFrame)
  {
    std::cout << "FrameParser truncated frame FAIL: wrong error code\n";
    return false;
  }

  std::cout << "FrameParser truncated frame PASS\n";
  return true;
}

bool test_winsock_loopback_with_parser()
{
  SocketInit init;
  if (!init.ok())
  {
    std::cout << "Winsock loopback FAIL: WSAStartup failed\n";
    return false;
  }

  constexpr std::uint16_t kTestPort = 15200;
  std::optional<Frame> received;

  std::thread server_thread([&]() {
    TcpListener listener;
    if (!listener.bind_and_listen("127.0.0.1", kTestPort))
    {
      return;
    }

    std::optional<TcpSocket> client = listener.accept();
    if (!client)
    {
      return;
    }

    FrameParser parser;
    std::uint8_t buffer[16];
    while (!received)
    {
      const int bytes = client->recv_bytes(buffer, sizeof(buffer));
      if (bytes <= 0)
      {
        parser.mark_eof();
        break;
      }

      parser.append(buffer, static_cast<std::size_t>(bytes));
      if (const auto frame = parser.try_pop_frame())
      {
        received = frame;
      }
    }
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  const auto encoded = make_sample_quote_frame();
  if (!encoded)
  {
    server_thread.join();
    std::cout << "Winsock loopback FAIL: could not encode sample frame\n";
    return false;
  }

  std::optional<TcpSocket> client = TcpSocket::connect_to("127.0.0.1", kTestPort);
  if (!client)
  {
    server_thread.join();
    std::cout << "Winsock loopback FAIL: connect failed\n";
    return false;
  }

  const std::size_t split_at = encoded->size() / 2;
  if (client->send_bytes(encoded->data(), split_at) != static_cast<int>(split_at))
  {
    server_thread.join();
    std::cout << "Winsock loopback FAIL: first send failed\n";
    return false;
  }

  const std::size_t remaining = encoded->size() - split_at;
  if (client->send_bytes(encoded->data() + split_at, remaining) != static_cast<int>(remaining))
  {
    server_thread.join();
    std::cout << "Winsock loopback FAIL: second send failed\n";
    return false;
  }

  client->close();
  server_thread.join();

  if (!received || received->header.msg_type != kMsgQuote || received->body.size() != kQuoteBodySize)
  {
    std::cout << "Winsock loopback FAIL: server did not parse quote frame\n";
    return false;
  }

  std::cout << "Winsock loopback PASS\n";
  return true;
}

bool test_rolling_vwap()
{
  RollingVwap vwap(30'000'000'000ULL);
  vwap.add_print(1'000'000'000ULL, 10'000, 10);
  vwap.add_print(2'000'000'000ULL, 20'000, 10);

  const auto px = vwap.vwap_px();
  if (!px || *px != 15'000 || vwap.total_qty() != 20)
  {
    std::cout << "RollingVwap FAIL\n";
    return false;
  }

  vwap.evict_through(32'000'000'001ULL);
  if (vwap.vwap_px() || vwap.total_qty() != 0)
  {
    std::cout << "RollingVwap eviction FAIL\n";
    return false;
  }

  std::cout << "RollingVwap PASS\n";
  return true;
}

bool test_engine_warmup_rejects()
{
  SlipstreamConfig config{};
  config.symbol = "SYNTH1";
  config.vwap_window_ms = 30'000;
  SlipstreamEngine engine(config);

  Trade trade{};
  std::memcpy(trade.symbol, "SYNTH1", 6);
  trade.ts_ns = 1'725'000'060'000'000'000ULL;
  trade.qty = 10;
  trade.px = 1'012'500;
  trade.aggressor = 'B';
  trade.id = 1;

  const NewOrder order = engine.evaluate_firm_trade(trade);
  if (order.status != 'R')
  {
    std::cout << "Engine warmup reject FAIL\n";
    return false;
  }

  std::cout << "Engine warmup reject PASS\n";
  return true;
}

bool test_md_listener_connection()
{
  SocketInit init;
  if (!init.ok())
  {
    std::cout << "MD listener connection FAIL: WSAStartup failed\n";
    return false;
  }

  constexpr std::uint16_t kTestPort = 15201;
  MdServerStats stats{};

  SlipstreamConfig config{};
  config.symbol = "SYNTH1";
  SlipstreamEngine engine(config);
  ServerControl control;
  SessionBroadcaster broadcaster;

  std::thread server_thread([&]() {
    TcpListener listener;
    if (!listener.bind_and_listen("127.0.0.1", kTestPort))
    {
      return;
    }

    std::optional<TcpSocket> client = listener.accept();
    if (!client)
    {
      return;
    }

    TcpFrameSession session(std::move(*client));
    stats = serve_md_session(session, engine, control, broadcaster);
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  MdClientOptions options;
  options.host = "127.0.0.1";
  options.port = kTestPort;
  options.csv_path = "QandT.csv";
  options.symbol_filter = "SYNTH1";
  options.max_events = 5;

  if (run_md_replay(options) != 0)
  {
    server_thread.join();
    std::cout << "MD listener connection FAIL: md replay failed\n";
    return false;
  }

  server_thread.join();

  if (stats.quotes_received + stats.trades_received != 5)
  {
    std::cout << "MD listener connection FAIL: expected 5 events, got quotes="
              << stats.quotes_received << " trades=" << stats.trades_received << '\n';
    return false;
  }

  std::cout << "MD listener connection PASS\n";
  return true;
}

bool test_oe_listener_connection()
{
  SocketInit init;
  if (!init.ok())
  {
    std::cout << "OE listener connection FAIL: WSAStartup failed\n";
    return false;
  }

  constexpr std::uint16_t kTestPort = 15202;
  OeServerStats stats{};

  SlipstreamConfig config{};
  config.symbol = "SYNTH1";
  SlipstreamEngine engine(config);
  ServerControl control;
  SessionBroadcaster broadcaster;

  std::thread server_thread([&]() {
    TcpListener listener;
    if (!listener.bind_and_listen("127.0.0.1", kTestPort))
    {
      return;
    }

    std::optional<TcpSocket> client = listener.accept();
    if (!client)
    {
      return;
    }

    TcpFrameSession session(std::move(*client));
    stats = serve_oe_session(session, engine, control, broadcaster);
  });

  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  OeClientOptions options;
  options.host = "127.0.0.1";
  options.port = kTestPort;
  options.csv_path = "QandT.csv";
  options.symbol_filter = "SYNTH1";
  options.max_trades = 3;

  OeReplayStats replay_stats{};
  if (run_oe_replay(options, &replay_stats) != 0)
  {
    server_thread.join();
    std::cout << "OE listener connection FAIL: oe replay failed\n";
    return false;
  }

  server_thread.join();

  if (stats.trades_received != 3 || stats.new_orders_sent != 3)
  {
    std::cout << "OE listener connection FAIL: expected 3 trades and 3 NewOrders, got trades="
              << stats.trades_received << " new_orders=" << stats.new_orders_sent << '\n';
    return false;
  }

  if (replay_stats.trades_sent != 3 || replay_stats.new_orders_received != 3)
  {
    std::cout << "OE listener connection FAIL: client stats mismatch\n";
    return false;
  }

  std::cout << "OE listener connection PASS\n";
  return true;
}

}  // namespace

int main()
{
  bool ok = true;

  ok = test_round_trip("Quote", kQuoteBodySize, make_sample_quote(), encode_quote, decode_quote, quotes_equal) && ok;
  ok = test_round_trip("Trade", kTradeBodySize, make_sample_trade(), encode_trade, decode_trade, trades_equal) && ok;
  ok = test_round_trip(
    "Heartbeat",
    kHeartbeatBodySize,
    make_sample_heartbeat(),
    encode_heartbeat,
    decode_heartbeat,
    heartbeats_equal) && ok;
  ok = test_round_trip(
    "SessionControl",
    kSessionControlBodySize,
    make_sample_session_control(),
    encode_session_control,
    decode_session_control,
    session_controls_equal) && ok;
  ok = test_round_trip(
    "NewOrder",
    kNewOrderBodySize,
    make_sample_new_order(),
    encode_new_order,
    decode_new_order,
    new_orders_equal) && ok;
  ok = test_round_trip(
    "ExecReport",
    kExecReportBodySize,
    make_sample_exec_report(),
    encode_exec_report,
    decode_exec_report,
    exec_reports_equal) && ok;

  ok = test_frame_parser_complete_frame() && ok;
  ok = test_frame_parser_split_reads() && ok;
  ok = test_frame_parser_multiple_frames() && ok;
  ok = test_frame_parser_invalid_body_length() && ok;
  ok = test_frame_parser_truncated_frame() && ok;
  ok = test_rolling_vwap() && ok;
  ok = test_engine_warmup_rejects() && ok;
  ok = test_winsock_loopback_with_parser() && ok;
  ok = test_md_listener_connection() && ok;
  ok = test_oe_listener_connection() && ok;

  return ok ? 0 : 1;
}
