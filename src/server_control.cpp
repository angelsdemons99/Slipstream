#include "../include/server_control.hpp"

void SessionBroadcaster::set_md_session(TcpFrameSession* session)
{
  std::lock_guard lock(mutex_);
  md_session_ = session;
}

void SessionBroadcaster::set_oe_session(TcpFrameSession* session)
{
  std::lock_guard lock(mutex_);
  oe_session_ = session;
}

void SessionBroadcaster::clear_md_session()
{
  std::lock_guard lock(mutex_);
  md_session_ = nullptr;
}

void SessionBroadcaster::clear_oe_session()
{
  std::lock_guard lock(mutex_);
  oe_session_ = nullptr;
}

void SessionBroadcaster::send_to(TcpFrameSession* session, const std::uint8_t state, const std::uint64_t ts_ns)
{
  if (!session)
  {
    return;
  }

  const SessionControl control{ts_ns, state};
  const Frame frame{
    {kSessionControlBodySize, kMsgSessionControl, 1},
    encode_session_control(control),
  };
  session->send_frame(frame);
}

void SessionBroadcaster::broadcast_session_control(const std::uint8_t state, const std::uint64_t ts_ns)
{
  std::lock_guard lock(mutex_);
  send_to(md_session_, state, ts_ns);
  send_to(oe_session_, state, ts_ns);
}
