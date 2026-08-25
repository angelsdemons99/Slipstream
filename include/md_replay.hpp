#pragma once

#include <cstdint>
#include <optional>
#include <string>

struct MdClientOptions {
  std::string csv_path = "QandT.csv";
  std::string host = "127.0.0.1";
  std::uint16_t port = 14200;
  std::optional<std::string> symbol_filter;
  std::optional<std::size_t> max_quotes;
};

int run_md_replay(const MdClientOptions& options);
