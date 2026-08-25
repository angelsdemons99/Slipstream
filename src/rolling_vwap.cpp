#include "../include/rolling_vwap.hpp"

RollingVwap::RollingVwap(const std::uint64_t window_ns)
  : window_ns_(window_ns)
{
}

void RollingVwap::add_print(const std::uint64_t ts_ns, const std::int64_t px, const std::uint32_t qty)
{
  prints_.push_back({ts_ns, px, qty});
  sum_px_qty_ += static_cast<__int128>(px) * qty;
  sum_qty_ += qty;
}

void RollingVwap::evict_through(const std::uint64_t now_ns)
{
  const std::uint64_t cutoff = now_ns > window_ns_ ? now_ns - window_ns_ : 0;
  while (!prints_.empty() && prints_.front().ts_ns < cutoff)
  {
    const VwapPrint front = prints_.front();
    sum_px_qty_ -= static_cast<__int128>(front.px) * front.qty;
    sum_qty_ -= front.qty;
    prints_.pop_front();
  }
}

std::optional<std::int64_t> RollingVwap::vwap_px() const
{
  if (sum_qty_ == 0)
  {
    return std::nullopt;
  }

  const __int128 numerator = sum_px_qty_;
  const __int128 denominator = static_cast<__int128>(sum_qty_);
  const __int128 rounded = (numerator + denominator / 2) / denominator;
  return static_cast<std::int64_t>(rounded);
}

std::uint64_t RollingVwap::total_qty() const
{
  return sum_qty_;
}
