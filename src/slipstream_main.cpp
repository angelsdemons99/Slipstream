#include "../include/md_session.hpp"
#include "../include/oe_session.hpp"
#include "../include/server_control.hpp"
#include "../include/slipstream_engine.hpp"
#include "../include/socket.hpp"

#include <chrono>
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
  std::uint32_t max_quantity = 500;
  double participation_cap = 0.15;
  std::uint64_t vwap_window_ms = 30'000;
  double band_bps = 25.5;
  std::string transport = "tcp";
  bool no_console = false;
};

void print_usage()
{
  std::cout
    << "Usage: slipstream --symbol <symbol>"
    << " [--md-host <host>] [--md-port <port>]"
    << " [--oe-host <host>] [--oe-port <port>]"
    << " [--max-quantity <qty>] [--participation-cap <cap>]"
    << " [--vwap-window-ms <ms>] [--band-bps <bps>]"
    << " [--transport tcp] [--no-console]\n"
    << "  Listens for MD and OE clients. Console commands: halt, open, close, quit\n";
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
    if (arg == "--max-quantity" && i + 1 < argc)
    {
      options.max_quantity = static_cast<std::uint32_t>(std::stoul(argv[++i]));
      continue;
    }
    if (arg == "--participation-cap" && i + 1 < argc)
    {
      options.participation_cap = std::stod(argv[++i]);
      continue;
    }
    if (arg == "--vwap-window-ms" && i + 1 < argc)
    {
      options.vwap_window_ms = static_cast<std::uint64_t>(std::stoull(argv[++i]));
      continue;
    }
    if (arg == "--band-bps" && i + 1 < argc)
    {
      options.band_bps = std::stod(argv[++i]);
      continue;
    }
    if (arg == "--transport" && i + 1 < argc)
    {
      options.transport = argv[++i];
      continue;
    }
    if (arg == "--no-console")
    {
      options.no_console = true;
      continue;
    }

    std::cerr << "Unknown or incomplete argument: " << arg << '\n';
    print_usage();
    return std::nullopt;
  }

  if (options.transport != "tcp")
  {
    std::cerr << "Only --transport tcp is supported in this build.\n";
    return std::nullopt;
  }

  return options;
}

struct SessionResults {
  MdServerStats md{};
  OeServerStats oe{};
  bool md_parser_error = false;
  bool oe_parser_error = false;
  bool md_connected = false;
  bool oe_connected = false;
};

std::uint64_t now_ts_ns()
{
  return static_cast<std::uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now().time_since_epoch())
      .count());
}

void run_console_loop(
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster)
{
  std::cout << "Console ready. Commands: halt | open | close | quit\n";

  std::string line;
  while (!control.shutdown.load() && std::getline(std::cin, line))
  {
    if (line == "halt")
    {
      engine.set_halted(true);
      broadcaster.broadcast_session_control(1, now_ts_ns());
      std::cout << "Session HALTED\n";
    }
    else if (line == "open")
    {
      engine.set_halted(false);
      broadcaster.broadcast_session_control(0, now_ts_ns());
      std::cout << "Session OPEN\n";
    }
    else if (line == "close" || line == "quit")
    {
      control.close_requested.store(true);
      control.shutdown.store(true);
      broadcaster.broadcast_session_control(2, now_ts_ns());
      std::cout << "Session CLOSE requested\n";
      break;
    }
    else if (!line.empty())
    {
      std::cout << "Unknown command: " << line << '\n';
    }
  }
}

SessionResults run_md_listener(
  const SlipstreamOptions& options,
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster)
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

  results.md_connected = true;
  std::cout << "MD client connected.\n";
  TcpFrameSession session(std::move(*client));
  results.md = serve_md_session(session, engine, control, broadcaster);
  results.md_parser_error = session.has_parser_error();
  return results;
}

SessionResults run_oe_listener(
  const SlipstreamOptions& options,
  SlipstreamEngine& engine,
  ServerControl& control,
  SessionBroadcaster& broadcaster)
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

  results.oe_connected = true;
  std::cout << "OE client connected.\n";
  TcpFrameSession session(std::move(*client));
  results.oe = serve_oe_session(session, engine, control, broadcaster);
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

  SlipstreamConfig config{};
  config.symbol = options->symbol;
  config.max_quantity = options->max_quantity;
  config.participation_cap = options->participation_cap;
  config.vwap_window_ms = options->vwap_window_ms;
  config.band_bps = options->band_bps;

  SlipstreamEngine engine(config);
  ServerControl control;
  SessionBroadcaster broadcaster;

  std::cout << "Slipstream starting (symbol=" << options->symbol
            << ", vwap_window_ms=" << options->vwap_window_ms
            << ", band_bps=" << options->band_bps << ")\n";

  SessionResults md_results{};
  SessionResults oe_results{};

  std::optional<std::thread> console_thread;
  if (!options->no_console)
  {
    console_thread.emplace(run_console_loop, std::ref(engine), std::ref(control), std::ref(broadcaster));
  }

  std::thread md_thread([&]() {
    md_results = run_md_listener(*options, engine, control, broadcaster);
  });

  std::thread oe_thread([&]() {
    oe_results = run_oe_listener(*options, engine, control, broadcaster);
  });

  md_thread.join();
  oe_thread.join();
  control.shutdown.store(true);
  if (console_thread && console_thread->joinable())
  {
    console_thread->detach();
  }

  if (md_results.md_parser_error || oe_results.oe_parser_error)
  {
    std::cerr << "Session ended with parser error.\n";
    return 1;
  }

  std::cout << "MD session closed. quotes=" << md_results.md.quotes_received
            << " market_trades=" << md_results.md.trades_received << '\n';
  std::cout << "OE session closed. firm_trades=" << oe_results.oe.trades_received
            << " new_orders=" << oe_results.oe.new_orders_sent
            << " accepts=" << oe_results.oe.accepts
            << " rejects=" << oe_results.oe.rejects << '\n';

  print_execution_report(engine.build_report());
  return 0;
}
