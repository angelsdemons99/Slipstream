#pragma once

#include "frame_parser.hpp"
#include "protocol.hpp"
#include "socket.hpp"

#include <cstddef>
#include <optional>
#include <vector>

class TcpFrameSession {
public:
  explicit TcpFrameSession(TcpSocket socket);

  std::optional<Frame> try_recv_frame();
  bool send_bytes(const std::uint8_t* data, std::size_t size);
  bool send_frame(const Frame& frame);

  bool is_closed() const;
  bool has_parser_error() const;
  FrameParser::Error parser_error() const;

private:
  bool read_more();

  TcpSocket socket_;
  FrameParser parser_;
  bool closed_ = false;
};

using MdSession = TcpFrameSession;
using OeSession = TcpFrameSession;
