#pragma once

#include <vector>
#include <cstdint>
#include <array>
#include <optional>


struct FrameHeader {
  std::uint16_t body_len;
  std::uint8_t msg_type;
  std::uint8_t version;
};

struct Frame {
  FrameHeader header;
  std::vector<uint8_t> body;
};

struct Quote {
  char symbol[12];
  std::uint64_t ts_ns;
  std::uint32_t bid_qty;
  std::int64_t bid_px;
  std::uint32_t ask_qty;
  std::int64_t ask_px;
};

struct Trade {
  char symbol[12];
  std::uint64_t ts_ns;
  std::uint32_t qty;
  std::int64_t px;
  char aggressor;
  std::int64_t id;
};

struct Heartbeat {
  std::uint64_t ts_ns;
};

struct SessionControl {
  std::uint64_t ts_ns;
  std::uint8_t state;  // 0=OPEN, 1=HALT, 2=CLOSE
};

struct NewOrder {
  std::uint64_t client_order_id;
  char symbol[12];
  char status;  // 'A' or 'R'
  std::uint64_t ts_ns;
  std::int64_t trade_id;
  char side;  // 'B' or 'S'
  std::uint32_t qty;
  std::int64_t limit_px;
};

struct ExecReport {
  std::uint64_t client_order_id;
  std::uint64_t ts_ns;
  std::uint8_t status;  // 0=ACK, 1=FILL, 2=PARTIAL, 3=REJECT
  std::uint32_t filled_qty;
  std::int64_t avg_px;
  std::uint8_t reason_code;  // 0=none, 1=risk, 2=price, 3=size, 4=throttle
};

constexpr std::uint8_t kMsgQuote = 1;
constexpr std::uint8_t kMsgTrade = 2;
constexpr std::uint8_t kMsgHeartbeat = 3;
constexpr std::uint8_t kMsgSessionControl = 4;
constexpr std::uint8_t kMsgNewOrder = 10;
constexpr std::uint8_t kMsgExecReport = 11;

constexpr std::size_t kQuoteBodySize = 44;
constexpr std::size_t kTradeBodySize = 49;
constexpr std::size_t kHeartbeatBodySize = 8;
constexpr std::size_t kSessionControlBodySize = 9;
// PDF lists 42 bytes; packed field sizes sum to 50 (includes limit_px).
constexpr std::size_t kNewOrderBodySize = 50;
constexpr std::size_t kExecReportBodySize = 30;

std::array<std::uint8_t,4> encode_header(const FrameHeader& header);

FrameHeader decode_header(const std::array<std::uint8_t, 4>& decodeme);

std::optional<std::vector<std::uint8_t>> encode_frame(const Frame& frame);

std::optional<Frame> decode_frame(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_quote(const Quote& quote);

std::optional<Quote> decode_quote(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_trade(const Trade& trade);

std::optional<Trade> decode_trade(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_heartbeat(const Heartbeat& heartbeat);

std::optional<Heartbeat> decode_heartbeat(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_session_control(const SessionControl& session_control);

std::optional<SessionControl> decode_session_control(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_new_order(const NewOrder& new_order);

std::optional<NewOrder> decode_new_order(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_exec_report(const ExecReport& exec_report);

std::optional<ExecReport> decode_exec_report(const std::vector<std::uint8_t>& decodeme);
