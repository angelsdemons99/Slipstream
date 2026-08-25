#include "../include/md_session.hpp"

#include <cstring>

namespace {

bool symbol_matches_filter(const char symbol[12], const std::optional<std::string>& symbol_filter)
{
  if (!symbol_filter)
  {
    return true;
  }

  char expected[12]{};
  const std::size_t copy_len = symbol_filter->size() < 12 ? symbol_filter->size() : 12;
  std::memcpy(expected, symbol_filter->data(), copy_len);
  return std::strncmp(symbol, expected, 12) == 0;
}

}  // namespace

MdServerStats serve_md_session(TcpFrameSession& session, const std::optional<std::string>& symbol_filter)
{
  MdServerStats stats{};

  while (!session.is_closed() && !session.has_parser_error())
  {
    const auto frame = session.try_recv_frame();
    if (!frame)
    {
      if (session.is_closed() || session.has_parser_error())
      {
        break;
      }
      continue;
    }

    switch (frame->header.msg_type)
    {
    case kMsgQuote:
    {
      const auto quote = decode_quote(frame->body);
      if (!quote)
      {
        ++stats.ignored_messages;
        break;
      }

      if (!symbol_matches_filter(quote->symbol, symbol_filter))
      {
        ++stats.symbol_mismatches;
        break;
      }

      ++stats.quotes_received;
      break;
    }
    case kMsgTrade:
      ++stats.trades_received;
      break;
    case kMsgHeartbeat:
      ++stats.heartbeats_received;
      break;
    case kMsgSessionControl:
      ++stats.session_controls_received;
      break;
    default:
      ++stats.ignored_messages;
      break;
    }
  }

  return stats;
}
