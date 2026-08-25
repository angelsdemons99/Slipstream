#pragma once

#include "protocol.hpp"

#include <cstddef>
#include <optional>

// M4 transport seam — TCP is the default implementation via TcpFrameSession.
class IFeedTransport {
public:
  virtual ~IFeedTransport() = default;

  virtual bool send_frame(const Frame& frame) = 0;
  virtual std::optional<Frame> try_recv_frame() = 0;
  virtual bool is_closed() const = 0;
};
