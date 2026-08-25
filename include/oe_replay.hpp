#pragma once

#include <cstdint>
#include <optional>
#include <string>

struct OeClientOptions {
  std::string csv_path = "QandT.csv";
  std::string host = "127.0.0.1";
  std::uint16_t port = 14300;
  std::optional<std::string> symbol_filter;
  std::optional<std::size_t> max_trades;
};

struct OeReplayStats {
  std::size_t trades_sent = 0;
  std::size_t new_orders_received = 0;
  std::size_t accepts = 0;
  std::size_t rejects = 0;
};

int run_oe_replay(const OeClientOptions& options, OeReplayStats* stats = nullptr);
