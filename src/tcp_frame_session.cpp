#include "../include/tcp_frame_session.hpp"

TcpFrameSession::TcpFrameSession(TcpSocket socket)
  : socket_(std::move(socket))
{
}

std::optional<Frame> TcpFrameSession::try_recv_frame()
{
  if (closed_ || has_parser_error())
  {
    return std::nullopt;
  }

  if (const auto frame = parser_.try_pop_frame())
  {
    return frame;
  }

  if (has_parser_error())
  {
    return std::nullopt;
  }

  if (!read_more())
  {
    closed_ = true;
    parser_.mark_eof();
    return parser_.try_pop_frame();
  }

  return parser_.try_pop_frame();
}

bool TcpFrameSession::send_bytes(const std::uint8_t* data, const std::size_t size)
{
  std::size_t sent_total = 0;
  while (sent_total < size)
  {
    const int sent = socket_.send_bytes(data + sent_total, size - sent_total);
    if (sent <= 0)
    {
      return false;
    }
    sent_total += static_cast<std::size_t>(sent);
  }
  return true;
}

bool TcpFrameSession::send_frame(const Frame& frame)
{
  const auto encoded = encode_frame(frame);
  if (!encoded)
  {
    return false;
  }
  return send_bytes(encoded->data(), encoded->size());
}

bool TcpFrameSession::is_closed() const
{
  return closed_;
}

bool TcpFrameSession::has_parser_error() const
{
  return parser_.has_error();
}

FrameParser::Error TcpFrameSession::parser_error() const
{
  return parser_.error();
}

bool TcpFrameSession::read_more()
{
  std::uint8_t buffer[4096];
  const int bytes = socket_.recv_bytes(buffer, sizeof(buffer));
  if (bytes > 0)
  {
    parser_.append(buffer, static_cast<std::size_t>(bytes));
    return true;
  }

  return false;
}
