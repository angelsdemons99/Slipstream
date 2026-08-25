#include "../include/fixed_point.hpp"

#include <cmath>
#include <sstream>

double fixed_to_double(const std::int64_t fixed)
{
  return static_cast<double>(fixed) / 10'000.0;
}

std::string fixed_to_string(const std::int64_t fixed, const int precision)
{
  std::ostringstream stream;
  stream.setf(std::ios::fixed);
  stream.precision(precision);
  stream << fixed_to_double(fixed);
  return stream.str();
}
