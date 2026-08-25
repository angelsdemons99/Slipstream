#include "../include/protocol.hpp"

#include <cstring>
#include <optional>
#include <type_traits>

namespace {

template <typename T>
void append_le(std::vector<std::uint8_t>& out, T value)
{
  const std::size_t offset = out.size();
  out.resize(offset + sizeof(T));

  using U = std::make_unsigned_t<T>;
  const U bits = static_cast<U>(value);
  for (std::size_t i = 0; i < sizeof(T); ++i)
  {
    out[offset + i] = static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFF);
  }
}

template <typename T>
T read_le(const std::uint8_t* data)
{
  using U = std::make_unsigned_t<T>;
  U bits = 0;
  for (std::size_t i = 0; i < sizeof(T); ++i)
  {
    bits |= static_cast<U>(static_cast<U>(data[i]) << (8 * i));
  }
  return static_cast<T>(bits);
}

constexpr std::size_t kTradePaddingSize = 8;

}  // namespace

std::array<std::uint8_t, 4> encode_header(const FrameHeader& header)
{
  return {
    static_cast<std::uint8_t>(header.body_len & 0xFF),
    static_cast<std::uint8_t>((header.body_len >> 8) & 0xFF),
    header.msg_type,
    header.version,
  };
}

FrameHeader decode_header(const std::array<std::uint8_t, 4>& decodeme)
{
  return {
    static_cast<std::uint16_t>(decodeme[0] | (static_cast<std::uint16_t>(decodeme[1]) << 8)),
    decodeme[2],
    decodeme[3],
  };
}

std::optional<std::vector<std::uint8_t>> encode_frame(const Frame& frame)
{
  if (frame.body.size() != frame.header.body_len)
  {
    return std::nullopt;
  }

  const auto header_bytes = encode_header(frame.header);

  std::vector<std::uint8_t> encoded;
  encoded.reserve(header_bytes.size() + frame.body.size());
  encoded.insert(encoded.end(), header_bytes.begin(), header_bytes.end());
  encoded.insert(encoded.end(), frame.body.begin(), frame.body.end());
  return encoded;
}

std::optional<Frame> decode_frame(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() < 4)
  {
    return std::nullopt;
  }

  std::array<std::uint8_t, 4> header_bytes{};
  std::memcpy(header_bytes.data(), decodeme.data(), header_bytes.size());

  Frame frame;
  frame.header = decode_header(header_bytes);

  if (decodeme.size() != 4u + frame.header.body_len)
  {
    return std::nullopt;
  }

  frame.body.assign(decodeme.begin() + 4, decodeme.end());
  return frame;
}

std::vector<std::uint8_t> encode_quote(const Quote& quote)
{
  std::vector<std::uint8_t> encoded;
  encoded.resize(12);
  std::memcpy(encoded.data(), quote.symbol, 12);

  append_le(encoded, quote.ts_ns);
  append_le(encoded, quote.bid_qty);
  append_le(encoded, quote.bid_px);
  append_le(encoded, quote.ask_qty);
  append_le(encoded, quote.ask_px);

  return encoded;
}

std::optional<Quote> decode_quote(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kQuoteBodySize)
  {
    return std::nullopt;
  }

  Quote quote{};
  std::memcpy(quote.symbol, decodeme.data(), 12);

  const std::uint8_t* cursor = decodeme.data() + 12;
  quote.ts_ns = read_le<std::uint64_t>(cursor);
  cursor += 8;
  quote.bid_qty = read_le<std::uint32_t>(cursor);
  cursor += 4;
  quote.bid_px = read_le<std::int64_t>(cursor);
  cursor += 8;
  quote.ask_qty = read_le<std::uint32_t>(cursor);
  cursor += 4;
  quote.ask_px = read_le<std::int64_t>(cursor);

  return quote;
}

std::vector<std::uint8_t> encode_trade(const Trade& trade)
{
  std::vector<std::uint8_t> encoded;
  encoded.resize(12);
  std::memcpy(encoded.data(), trade.symbol, 12);

  append_le(encoded, trade.ts_ns);
  append_le(encoded, trade.qty);
  append_le(encoded, trade.px);
  encoded.push_back(static_cast<std::uint8_t>(trade.aggressor));
  encoded.insert(encoded.end(), kTradePaddingSize, 0);
  append_le(encoded, trade.id);

  return encoded;
}

std::optional<Trade> decode_trade(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kTradeBodySize)
  {
    return std::nullopt;
  }

  Trade trade{};
  std::memcpy(trade.symbol, decodeme.data(), 12);

  const std::uint8_t* cursor = decodeme.data() + 12;
  trade.ts_ns = read_le<std::uint64_t>(cursor);
  cursor += 8;
  trade.qty = read_le<std::uint32_t>(cursor);
  cursor += 4;
  trade.px = read_le<std::int64_t>(cursor);
  cursor += 8;
  trade.aggressor = static_cast<char>(cursor[0]);
  cursor += 1 + kTradePaddingSize;
  trade.id = read_le<std::int64_t>(cursor);

  return trade;
}

std::vector<std::uint8_t> encode_heartbeat(const Heartbeat& heartbeat)
{
  std::vector<std::uint8_t> encoded;
  append_le(encoded, heartbeat.ts_ns);
  return encoded;
}

std::optional<Heartbeat> decode_heartbeat(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kHeartbeatBodySize)
  {
    return std::nullopt;
  }

  Heartbeat heartbeat{};
  heartbeat.ts_ns = read_le<std::uint64_t>(decodeme.data());
  return heartbeat;
}

std::vector<std::uint8_t> encode_session_control(const SessionControl& session_control)
{
  std::vector<std::uint8_t> encoded;
  append_le(encoded, session_control.ts_ns);
  encoded.push_back(session_control.state);
  return encoded;
}

std::optional<SessionControl> decode_session_control(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kSessionControlBodySize)
  {
    return std::nullopt;
  }

  SessionControl session_control{};
  session_control.ts_ns = read_le<std::uint64_t>(decodeme.data());
  session_control.state = decodeme[8];
  return session_control;
}

std::vector<std::uint8_t> encode_new_order(const NewOrder& new_order)
{
  std::vector<std::uint8_t> encoded;
  append_le(encoded, new_order.client_order_id);
  const std::size_t symbol_offset = encoded.size();
  encoded.resize(symbol_offset + 12);
  std::memcpy(encoded.data() + symbol_offset, new_order.symbol, 12);
  encoded.push_back(static_cast<std::uint8_t>(new_order.status));
  append_le(encoded, new_order.ts_ns);
  append_le(encoded, new_order.trade_id);
  encoded.push_back(static_cast<std::uint8_t>(new_order.side));
  append_le(encoded, new_order.qty);
  append_le(encoded, new_order.limit_px);
  return encoded;
}

std::optional<NewOrder> decode_new_order(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kNewOrderBodySize)
  {
    return std::nullopt;
  }

  NewOrder new_order{};
  const std::uint8_t* cursor = decodeme.data();
  new_order.client_order_id = read_le<std::uint64_t>(cursor);
  cursor += 8;
  std::memcpy(new_order.symbol, cursor, 12);
  cursor += 12;
  new_order.status = static_cast<char>(cursor[0]);
  cursor += 1;
  new_order.ts_ns = read_le<std::uint64_t>(cursor);
  cursor += 8;
  new_order.trade_id = read_le<std::int64_t>(cursor);
  cursor += 8;
  new_order.side = static_cast<char>(cursor[0]);
  cursor += 1;
  new_order.qty = read_le<std::uint32_t>(cursor);
  cursor += 4;
  new_order.limit_px = read_le<std::int64_t>(cursor);

  return new_order;
}

std::vector<std::uint8_t> encode_exec_report(const ExecReport& exec_report)
{
  std::vector<std::uint8_t> encoded;
  append_le(encoded, exec_report.client_order_id);
  append_le(encoded, exec_report.ts_ns);
  encoded.push_back(exec_report.status);
  append_le(encoded, exec_report.filled_qty);
  append_le(encoded, exec_report.avg_px);
  encoded.push_back(exec_report.reason_code);
  return encoded;
}

std::optional<ExecReport> decode_exec_report(const std::vector<std::uint8_t>& decodeme)
{
  if (decodeme.size() != kExecReportBodySize)
  {
    return std::nullopt;
  }

  ExecReport exec_report{};
  const std::uint8_t* cursor = decodeme.data();
  exec_report.client_order_id = read_le<std::uint64_t>(cursor);
  cursor += 8;
  exec_report.ts_ns = read_le<std::uint64_t>(cursor);
  cursor += 8;
  exec_report.status = cursor[0];
  cursor += 1;
  exec_report.filled_qty = read_le<std::uint32_t>(cursor);
  cursor += 4;
  exec_report.avg_px = read_le<std::int64_t>(cursor);
  cursor += 8;
  exec_report.reason_code = cursor[0];

  return exec_report;
}
