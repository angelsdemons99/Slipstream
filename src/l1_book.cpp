#include "../include/l1_book.hpp"

void L1Book::update(const Quote& quote)
{
  bid_px = quote.bid_px;
  bid_qty = quote.bid_qty;
  ask_px = quote.ask_px;
  ask_qty = quote.ask_qty;
  valid = true;
}
