#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

class LatencyTracker {
public:
  void record(std::uint64_t latency_ns);

  std::uint64_t percentile(double p) const;
  std::size_t count() const;

private:
  std::vector<std::uint64_t> samples_;
};
