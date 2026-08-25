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

std::array<std::uint8_t,4> encode_header(const FrameHeader& header);

FrameHeader decode_header(const std::array<std::uint8_t, 4>& decodeme);

std::optional<std::vector<std::uint8_t>> encode_frame(const Frame& frame);

std::optional<Frame> decode_frame(const std::vector<std::uint8_t>& decodeme);

std::vector<std::uint8_t> encode_quote(const Quote& quote);
