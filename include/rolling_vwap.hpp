#pragma once

#include <cstdint>
#include <deque>
#include <optional>

struct VwapPrint {
  std::uint64_t ts_ns;
  std::int64_t px;
  std::uint32_t qty;
};

class RollingVwap {
public:
  explicit RollingVwap(std::uint64_t window_ns);

  void add_print(std::uint64_t ts_ns, std::int64_t px, std::uint32_t qty);
  void evict_through(std::uint64_t now_ns);

  std::optional<std::int64_t> vwap_px() const;
  std::uint64_t total_qty() const;

private:
  std::uint64_t window_ns_;
  std::deque<VwapPrint> prints_;
  __int128 sum_px_qty_ = 0;
  std::uint64_t sum_qty_ = 0;
};
