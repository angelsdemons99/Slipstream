#include "../include/frame_parser.hpp"

#include <array>
#include <cstring>

namespace {

constexpr std::uint16_t kMaxBodyLength = 256;

}  // namespace

void FrameParser::append(const std::uint8_t* data, std::size_t size)
{
  if (error_ != Error::None || size == 0)
  {
    return;
  }

  buffer_.insert(buffer_.end(), data, data + size);
}

void FrameParser::append(const std::vector<std::uint8_t>& data)
{
  append(data.data(), data.size());
}

std::optional<Frame> FrameParser::try_pop_frame()
{
  if (error_ != Error::None)
  {
    return std::nullopt;
  }

  if (buffer_.size() < 4)
  {
    return std::nullopt;
  }

  std::array<std::uint8_t, 4> header_bytes{};
  std::memcpy(header_bytes.data(), buffer_.data(), header_bytes.size());
  const FrameHeader header = decode_header(header_bytes);

  if (header.body_len > kMaxBodyLength)
  {
    error_ = Error::InvalidBodyLength;
    return std::nullopt;
  }

  const std::size_t frame_size = 4u + header.body_len;
  if (buffer_.size() < frame_size)
  {
    return std::nullopt;
  }

  Frame frame;
  frame.header = header;
  frame.body.assign(buffer_.begin() + 4, buffer_.begin() + static_cast<std::ptrdiff_t>(frame_size));
  buffer_.erase(buffer_.begin(), buffer_.begin() + static_cast<std::ptrdiff_t>(frame_size));
  return frame;
}

void FrameParser::mark_eof()
{
  if (error_ != Error::None)
  {
    return;
  }

  if (!buffer_.empty())
  {
    error_ = Error::TruncatedFrame;
  }
}

bool FrameParser::has_error() const
{
  return error_ != Error::None;
}

FrameParser::Error FrameParser::error() const
{
  return error_;
}

void FrameParser::clear_error()
{
  error_ = Error::None;
  buffer_.clear();
}

std::size_t FrameParser::buffered_bytes() const
{
  return buffer_.size();
}
