#pragma once

#include "protocol.hpp"

struct L1Book {
  bool valid = false;
  std::int64_t bid_px = 0;
  std::uint32_t bid_qty = 0;
  std::int64_t ask_px = 0;
  std::uint32_t ask_qty = 0;

  void update(const Quote& quote);
};
