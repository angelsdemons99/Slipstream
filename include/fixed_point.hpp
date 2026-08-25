#pragma once

#include <cstdint>
#include <string>

double fixed_to_double(std::int64_t fixed);

std::string fixed_to_string(std::int64_t fixed, int precision = 4);
