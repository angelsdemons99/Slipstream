#include "../include/md_replay.hpp"
#include "../include/socket.hpp"

#include <iostream>
#include <optional>
#include <string>

namespace {

void print_usage()
{
  std::cout
    << "Usage: md_client --csv <path> [--host <host>] [--port <port>] [--symbol <symbol>] [--max-quotes <n>]\n"
    << "  Replays quote rows from the CSV over TCP using wall-clock-relative timing.\n";
}

std::optional<MdClientOptions> parse_args(int argc, char** argv)
{
  MdClientOptions options;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h")
    {
      print_usage();
      return std::nullopt;
    }
    if (arg == "--csv" && i + 1 < argc)
    {
      options.csv_path = argv[++i];
      continue;
    }
    if (arg == "--host" && i + 1 < argc)
    {
      options.host = argv[++i];
      continue;
    }
    if (arg == "--port" && i + 1 < argc)
    {
      options.port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
      continue;
    }
    if (arg == "--symbol" && i + 1 < argc)
    {
      options.symbol_filter = argv[++i];
      continue;
    }
    if (arg == "--max-quotes" && i + 1 < argc)
    {
      options.max_quotes = static_cast<std::size_t>(std::stoull(argv[++i]));
      continue;
    }

    std::cerr << "Unknown or incomplete argument: " << arg << '\n';
    print_usage();
    return std::nullopt;
  }

  return options;
}

}  // namespace

int main(int argc, char** argv)
{
  const auto options = parse_args(argc, argv);
  if (!options)
  {
    return 0;
  }

  SocketInit socket_init;
  if (!socket_init.ok())
  {
    std::cerr << "Failed to initialize Windows sockets.\n";
    return 1;
  }

  return run_md_replay(*options);
}
