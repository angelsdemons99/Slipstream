#pragma once

#include "server_control.hpp"
#include "slipstream_engine.hpp"
#include "tcp_frame_session.hpp"

#include <cstddef>

struct OeServerStats {
  std::size_t trades_received = 0;
  std::size_t new_orders_sent = 0;
  std::size_t accepts = 0;
  std::size_t rejects = 0;
  std::size_t heartbeats_sent = 0;
  std::size_t symbol_mismatches = 0;
  std::size_t ignored_messages = 0;
};

OeServerStats serve_oe_session(
  TcpFrameSession& session,
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster);
