#include "../include/csv_reader.hpp"

#include <charconv>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::vector<std::string> split_csv_line(const std::string& line)
{
  std::vector<std::string> fields;
  std::string field;
  std::istringstream stream(line);
  while (std::getline(stream, field, ','))
  {
    fields.push_back(field);
  }
  return fields;
}

std::optional<std::uint32_t> parse_u32(std::string_view text)
{
  if (text.empty())
  {
    return std::nullopt;
  }

  std::uint32_t value = 0;
  const auto* begin = text.data();
  const auto* end = begin + text.size();
  const auto result = std::from_chars(begin, end, value);
  if (result.ec != std::errc{} || result.ptr != end)
  {
    return std::nullopt;
  }
  return value;
}

void copy_symbol(char (&out)[12], std::string_view symbol)
{
  for (char& c : out)
  {
    c = '\0';
  }
  const std::size_t copy_len = symbol.size() < 12 ? symbol.size() : 12;
  std::memcpy(out, symbol.data(), copy_len);
}

}  // namespace

std::optional<std::int64_t> decimal_to_fixed(const std::string_view decimal)
{
  if (decimal.empty())
  {
    return std::nullopt;
  }

  const std::size_t dot = decimal.find('.');
  const std::string_view whole_part = decimal.substr(0, dot);
  std::string_view frac_part = dot == std::string_view::npos ? std::string_view{} : decimal.substr(dot + 1);

  std::int64_t whole = 0;
  {
    const auto* begin = whole_part.data();
    const auto* end = begin + whole_part.size();
    const auto result = std::from_chars(begin, end, whole);
    if (result.ec != std::errc{} || result.ptr != end)
    {
      return std::nullopt;
    }
  }

  std::int64_t fraction = 0;
  if (!frac_part.empty())
  {
    std::string padded(frac_part);
    while (padded.size() < 4)
    {
      padded.push_back('0');
    }
    if (padded.size() > 4)
    {
      padded.resize(4);
    }

    const auto* begin = padded.data();
    const auto* end = begin + padded.size();
    const auto result = std::from_chars(begin, end, fraction);
    if (result.ec != std::errc{} || result.ptr != end)
    {
      return std::nullopt;
    }
  }

  return whole * 10'000 + fraction;
}

std::optional<std::uint64_t> parse_time_of_day_ms(const std::string_view timestamp)
{
  const std::size_t first_colon = timestamp.find(':');
  const std::size_t second_colon = timestamp.find(':', first_colon + 1);
  const std::size_t dot = timestamp.find('.', second_colon + 1);
  if (first_colon == std::string_view::npos || second_colon == std::string_view::npos || dot == std::string_view::npos)
  {
    return std::nullopt;
  }

  auto parse_component = [](std::string_view text) -> std::optional<int> {
    if (text.empty())
    {
      return std::nullopt;
    }
    int value = 0;
    const auto* begin = text.data();
    const auto* end = begin + text.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc{} || result.ptr != end)
    {
      return std::nullopt;
    }
    return value;
  };

  const auto hours = parse_component(timestamp.substr(0, first_colon));
  const auto minutes = parse_component(timestamp.substr(first_colon + 1, second_colon - first_colon - 1));
  const auto seconds = parse_component(timestamp.substr(second_colon + 1, dot - second_colon - 1));
  const auto millis = parse_component(timestamp.substr(dot + 1));

  if (!hours || !minutes || !seconds || !millis)
  {
    return std::nullopt;
  }

  return static_cast<std::uint64_t>(*hours) * 3'600'000ULL
    + static_cast<std::uint64_t>(*minutes) * 60'000ULL
    + static_cast<std::uint64_t>(*seconds) * 1'000ULL
    + static_cast<std::uint64_t>(*millis);
}

std::vector<CsvQuoteRow> load_quotes_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter)
{
  std::ifstream input(path);
  std::vector<CsvQuoteRow> quotes;
  if (!input)
  {
    return quotes;
  }

  std::string line;
  while (std::getline(input, line))
  {
    if (line.empty() || line[0] == '#')
    {
      continue;
    }

    const auto fields = split_csv_line(line);
    if (fields.size() < 7 || fields[0] == "Timestamp" || fields[1] != "Q")
    {
      continue;
    }

    if (symbol_filter && fields[2] != *symbol_filter)
    {
      continue;
    }

    const auto ms_since_midnight = parse_time_of_day_ms(fields[0]);
    const auto bid_px = decimal_to_fixed(fields[3]);
    const auto bid_qty = parse_u32(fields[4]);
    const auto ask_px = decimal_to_fixed(fields[5]);
    const auto ask_qty = parse_u32(fields[6]);
    if (!ms_since_midnight || !bid_px || !bid_qty || !ask_px || !ask_qty)
    {
      continue;
    }

    CsvQuoteRow row{};
    row.ms_since_midnight = *ms_since_midnight;
    copy_symbol(row.symbol, fields[2]);
    row.bid_px = *bid_px;
    row.bid_qty = *bid_qty;
    row.ask_px = *ask_px;
    row.ask_qty = *ask_qty;
    quotes.push_back(row);
  }

  return quotes;
}

Quote csv_row_to_quote(const CsvQuoteRow& row, const std::uint64_t base_ts_ns)
{
  Quote quote{};
  std::memcpy(quote.symbol, row.symbol, 12);
  quote.ts_ns = base_ts_ns + row.ms_since_midnight * 1'000'000ULL;
  quote.bid_qty = row.bid_qty;
  quote.bid_px = row.bid_px;
  quote.ask_qty = row.ask_qty;
  quote.ask_px = row.ask_px;
  return quote;
}

std::vector<CsvTradeRow> load_trades_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter)
{
  std::ifstream input(path);
  std::vector<CsvTradeRow> trades;
  if (!input)
  {
    return trades;
  }

  std::string line;
  while (std::getline(input, line))
  {
    if (line.empty() || line[0] == '#')
    {
      continue;
    }

    const auto fields = split_csv_line(line);
    if (fields.size() < 9 || fields[0] == "Timestamp" || fields[1] != "T")
    {
      continue;
    }

    if (symbol_filter && fields[2] != *symbol_filter)
    {
      continue;
    }

    const auto ms_since_midnight = parse_time_of_day_ms(fields[0]);
    const auto px = decimal_to_fixed(fields[7]);
    const auto qty = parse_u32(fields[8]);
    if (!ms_since_midnight || !px || !qty)
    {
      continue;
    }

    CsvTradeRow row{};
    row.ms_since_midnight = *ms_since_midnight;
    copy_symbol(row.symbol, fields[2]);
    row.px = *px;
    row.qty = *qty;
    row.aggressor = fields.size() > 9 && !fields[9].empty() ? fields[9][0] : '?';
    trades.push_back(row);
  }

  return trades;
}

std::vector<CsvMdEvent> load_md_events_from_csv(
  const std::string& path,
  const std::optional<std::string>& symbol_filter)
{
  const auto quotes = load_quotes_from_csv(path, symbol_filter);
  const auto trades = load_trades_from_csv(path, symbol_filter);

  std::vector<CsvMdEvent> events;
  events.reserve(quotes.size() + trades.size());

  for (const CsvQuoteRow& row : quotes)
  {
    CsvMdEvent event{};
    event.ms_since_midnight = row.ms_since_midnight;
    event.type = CsvMdEventType::Quote;
    event.quote = row;
    events.push_back(event);
  }

  for (const CsvTradeRow& row : trades)
  {
    CsvMdEvent event{};
    event.ms_since_midnight = row.ms_since_midnight;
    event.type = CsvMdEventType::Trade;
    event.trade = row;
    events.push_back(event);
  }

  std::sort(events.begin(), events.end(), [](const CsvMdEvent& a, const CsvMdEvent& b) {
    return a.ms_since_midnight < b.ms_since_midnight;
  });

  return events;
}

Trade csv_row_to_trade(const CsvTradeRow& row, const std::uint64_t base_ts_ns, const std::int64_t trade_id)
{
  Trade trade{};
  std::memcpy(trade.symbol, row.symbol, 12);
  trade.ts_ns = base_ts_ns + row.ms_since_midnight * 1'000'000ULL;
  trade.qty = row.qty;
  trade.px = row.px;
  trade.aggressor = row.aggressor;
  trade.id = trade_id;
  return trade;
}
