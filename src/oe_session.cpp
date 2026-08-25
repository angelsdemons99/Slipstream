#include "../include/oe_session.hpp"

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

char trade_side_from_aggressor(const char aggressor)
{
  if (aggressor == 'B' || aggressor == 'S')
  {
    return aggressor;
  }
  return '?';
}

}  // namespace

OeServerStats serve_oe_session(TcpFrameSession& session, const std::optional<std::string>& symbol_filter)
{
  OeServerStats stats{};
  std::uint64_t next_client_order_id = 1;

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

    if (frame->header.msg_type != kMsgTrade)
    {
      ++stats.ignored_messages;
      continue;
    }

    const auto trade = decode_trade(frame->body);
    if (!trade)
    {
      ++stats.ignored_messages;
      continue;
    }

    if (!symbol_matches_filter(trade->symbol, symbol_filter))
    {
      ++stats.symbol_mismatches;
      continue;
    }

    ++stats.trades_received;

    NewOrder new_order{};
    new_order.client_order_id = next_client_order_id++;
    std::memcpy(new_order.symbol, trade->symbol, 12);
    new_order.status = 'R';
    new_order.ts_ns = trade->ts_ns;
    new_order.trade_id = trade->id;
    new_order.side = trade_side_from_aggressor(trade->aggressor);
    new_order.qty = trade->qty;
    new_order.limit_px = trade->px;

    const Frame response{
      {static_cast<std::uint16_t>(kNewOrderBodySize), kMsgNewOrder, 1},
      encode_new_order(new_order),
    };

    if (session.send_frame(response))
    {
      ++stats.new_orders_sent;
    }
  }

  return stats;
}
