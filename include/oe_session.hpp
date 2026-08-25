#pragma once

#include "tcp_frame_session.hpp"

#include <cstddef>
#include <optional>
#include <string>

struct OeServerStats {
  std::size_t trades_received = 0;
  std::size_t new_orders_sent = 0;
  std::size_t symbol_mismatches = 0;
  std::size_t ignored_messages = 0;
};

OeServerStats serve_oe_session(TcpFrameSession& session, const std::optional<std::string>& symbol_filter);
