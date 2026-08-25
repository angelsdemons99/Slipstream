#pragma once

#include "server_control.hpp"
#include "slipstream_engine.hpp"
#include "tcp_frame_session.hpp"

#include <cstddef>

struct MdServerStats {
  std::size_t quotes_received = 0;
  std::size_t trades_received = 0;
  std::size_t heartbeats_received = 0;
  std::size_t session_controls_received = 0;
  std::size_t ignored_messages = 0;
  std::size_t symbol_mismatches = 0;
};

MdServerStats serve_md_session(
  TcpFrameSession& session,
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster);
