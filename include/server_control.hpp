#pragma once

#include "protocol.hpp"
#include "tcp_frame_session.hpp"

#include <atomic>
#include <mutex>

struct ServerControl {
  std::atomic<bool> shutdown{false};
  std::atomic<bool> close_requested{false};
};

class SessionBroadcaster {
public:
  void set_md_session(TcpFrameSession* session);
  void set_oe_session(TcpFrameSession* session);
  void clear_md_session();
  void clear_oe_session();

  void broadcast_session_control(std::uint8_t state, std::uint64_t ts_ns);

private:
  void send_to(TcpFrameSession* session, std::uint8_t state, std::uint64_t ts_ns);

  std::mutex mutex_;
  TcpFrameSession* md_session_ = nullptr;
  TcpFrameSession* oe_session_ = nullptr;
};
