#pragma once

#include "protocol.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct CsvQuoteRow {
  std::uint64_t ms_since_midnight;
  char symbol[12];
  std::int64_t bid_px;
  std::uint32_t bid_qty;
  std::int64_t ask_px;
  std::uint32_t ask_qty;
};

struct CsvTradeRow {
  std::uint64_t ms_since_midnight;
  char symbol[12];
  std::int64_t px;
  std::uint32_t qty;
  char aggressor;
};

enum class CsvMdEventType {
  Quote,
  Trade,
};

struct CsvMdEvent {
  std::uint64_t ms_since_midnight;
  CsvMdEventType type;
  CsvQuoteRow quote{};
  CsvTradeRow trade{};
};

std::optional<std::int64_t> decimal_to_fixed(std::string_view decimal);

std::optional<std::uint64_t> parse_time_of_day_ms(std::string_view timestamp);

std::vector<CsvQuoteRow> load_quotes_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter = std::nullopt);

std::vector<CsvTradeRow> load_trades_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter = std::nullopt);

std::vector<CsvMdEvent> load_md_events_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter = std::nullopt);

Quote csv_row_to_quote(const CsvQuoteRow& row, std::uint64_t base_ts_ns);

Trade csv_row_to_trade(const CsvTradeRow& row, std::uint64_t base_ts_ns, std::int64_t trade_id);
