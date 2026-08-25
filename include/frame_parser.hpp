#pragma once

#include "protocol.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

class FrameParser {
public:
  enum class Error {
    None,
    InvalidBodyLength,
    TruncatedFrame,
  };

  void append(const std::uint8_t* data, std::size_t size);
  void append(const std::vector<std::uint8_t>& data);

  std::optional<Frame> try_pop_frame();

  void mark_eof();

  bool has_error() const;
  Error error() const;
  void clear_error();

  std::size_t buffered_bytes() const;

private:
  std::vector<std::uint8_t> buffer_;
  Error error_ = Error::None;
};
