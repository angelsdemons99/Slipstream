#include "../include/latency_tracker.hpp"

#include <algorithm>
#include <cmath>

void LatencyTracker::record(const std::uint64_t latency_ns)
{
  samples_.push_back(latency_ns);
}

std::uint64_t LatencyTracker::percentile(const double p) const
{
  if (samples_.empty())
  {
    return 0;
  }

  std::vector<std::uint64_t> sorted = samples_;
  std::sort(sorted.begin(), sorted.end());

  const double rank = p * static_cast<double>(sorted.size() - 1);
  const std::size_t lower = static_cast<std::size_t>(std::floor(rank));
  const std::size_t upper = static_cast<std::size_t>(std::ceil(rank));
  if (lower == upper)
  {
    return sorted[lower];
  }

  const double weight = rank - static_cast<double>(lower);
  return static_cast<std::uint64_t>(
    static_cast<double>(sorted[lower]) * (1.0 - weight) + static_cast<double>(sorted[upper]) * weight);
}

std::size_t LatencyTracker::count() const
{
  return samples_.size();
}
