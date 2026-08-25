#include "../include/md_session.hpp"
#include "../include/oe_session.hpp"
#include "../include/socket.hpp"

#include <iostream>
#include <optional>
#include <string>
#include <thread>

namespace {

struct SlipstreamOptions {
  std::string symbol = "SYNTH1";
  std::string md_host = "127.0.0.1";
  std::uint16_t md_port = 14200;
  std::string oe_host = "127.0.0.1";
  std::uint16_t oe_port = 14300;
};

void print_usage()
{
  std::cout
    << "Usage: slipstream --symbol <symbol>"
    << " [--md-host <host>] [--md-port <port>]"
    << " [--oe-host <host>] [--oe-port <port>]\n"
    << "  Listens for MD and OE clients.\n";
}

std::optional<SlipstreamOptions> parse_args(int argc, char** argv)
{
  SlipstreamOptions options;
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h")
    {
      print_usage();
      return std::nullopt;
    }
    if (arg == "--symbol" && i + 1 < argc)
    {
      options.symbol = argv[++i];
      continue;
    }
    if (arg == "--md-host" && i + 1 < argc)
    {
      options.md_host = argv[++i];
      continue;
    }
    if (arg == "--md-port" && i + 1 < argc)
    {
      options.md_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
      continue;
    }
    if (arg == "--oe-host" && i + 1 < argc)
    {
      options.oe_host = argv[++i];
      continue;
    }
    if (arg == "--oe-port" && i + 1 < argc)
    {
      options.oe_port = static_cast<std::uint16_t>(std::stoi(argv[++i]));
      continue;
    }

    std::cerr << "Unknown or incomplete argument: " << arg << '\n';
    print_usage();
    return std::nullopt;
  }

  return options;
}

struct SessionResults {
  MdServerStats md{};
  OeServerStats oe{};
  bool md_parser_error = false;
  bool oe_parser_error = false;
};

SessionResults run_md_listener(const SlipstreamOptions& options)
{
  SessionResults results{};
  TcpListener listener;
  if (!listener.bind_and_listen(options.md_host.c_str(), options.md_port))
  {
    std::cerr << "Failed to listen for MD on " << options.md_host << ':' << options.md_port << '\n';
    return results;
  }

  std::cout << "Slipstream listening for MD client on " << options.md_host << ':' << options.md_port << '\n';

  std::optional<TcpSocket> client = listener.accept();
  if (!client)
  {
    std::cerr << "Failed to accept MD client.\n";
    return results;
  }

  std::cout << "MD client connected.\n";
  TcpFrameSession session(std::move(*client));
  results.md = serve_md_session(session, std::optional<std::string>{options.symbol});
  results.md_parser_error = session.has_parser_error();
  return results;
}

SessionResults run_oe_listener(const SlipstreamOptions& options)
{
  SessionResults results{};
  TcpListener listener;
  if (!listener.bind_and_listen(options.oe_host.c_str(), options.oe_port))
  {
    std::cerr << "Failed to listen for OE on " << options.oe_host << ':' << options.oe_port << '\n';
    return results;
  }

  std::cout << "Slipstream listening for OE client on " << options.oe_host << ':' << options.oe_port << '\n';

  std::optional<TcpSocket> client = listener.accept();
  if (!client)
  {
    std::cerr << "Failed to accept OE client.\n";
    return results;
  }

  std::cout << "OE client connected.\n";
  TcpFrameSession session(std::move(*client));
  results.oe = serve_oe_session(session, std::optional<std::string>{options.symbol});
  results.oe_parser_error = session.has_parser_error();
  return results;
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

  std::cout << "Slipstream starting (symbol=" << options->symbol << ")\n";

  SessionResults md_results{};
  SessionResults oe_results{};

  std::thread md_thread([&]() {
    md_results = run_md_listener(*options);
  });

  std::thread oe_thread([&]() {
    oe_results = run_oe_listener(*options);
  });

  md_thread.join();
  oe_thread.join();

  if (md_results.md_parser_error || oe_results.oe_parser_error)
  {
    std::cerr << "Session ended with parser error.\n";
    return 1;
  }

  std::cout << "MD session closed. quotes received: " << md_results.md.quotes_received << '\n';
  std::cout << "OE session closed. trades received: " << oe_results.oe.trades_received
            << ", new orders sent: " << oe_results.oe.new_orders_sent << '\n';

  return 0;
}
