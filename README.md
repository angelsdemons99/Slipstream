# Slipstream

A single-instrument **execution backtesting engine** in C++ (GetCracked GC-DEV-04). Slipstream replays historical market data from `QandT.csv`, maintains a binary GCMD/1 + GCOE/1 wire protocol, and will eventually validate firm trades against a rolling VWAP benchmark.

## What it does

Slipstream simulates a trading firm's **execution layer**:

- **MD client** replays **quotes** (what the market offered)
- **OE client** replays **trades** (what your firm did)
- **Slipstream server** receives both feeds over TCP and (in later milestones) decides whether each trade should have been accepted

This is **execution backtesting**, not a live trading bot.

## Milestone status

| Milestone | Description | Status |
|-----------|-------------|--------|
| **M1** | Codecs, frame parser, CSV replay clients | Mostly complete |
| **M2** | Rolling VWAP, L1 book, full server logic | Not started |
| **M3** | Decision engine, accept/reject NewOrder path | Stub only (`R` on all trades) |
| **M4** | Performance metrics, transport swap | Not started |

### M1 deliverables implemented

- GCMD/1 codecs: Quote, Trade, Heartbeat, SessionControl
- GCOE/1 codecs: NewOrder, ExecReport
- Streaming `FrameParser` (handles split TCP reads)
- Windows Winsock TCP layer
- `md_client` — quote replay from CSV with wall-clock timing
- `oe_client` — trade replay + receive `NewOrder` responses
- `slipstream` — MD + OE TCP listeners
- `slipstream_tests` — codec, parser, and connection tests

## Project layout

```
include/
  protocol.hpp          # Message structs + encode/decode API
  frame_parser.hpp      # Streaming frame reassembly
  tcp_frame_session.hpp # TCP send/recv with frame parser
  csv_reader.hpp        # QandT.csv parsing
  md_session.hpp        # MD server session handler
  oe_session.hpp        # OE server session handler
  md_replay.hpp         # MD client replay logic
  oe_replay.hpp         # OE client replay logic
  socket.hpp            # Winsock wrappers

src/
  slipstream_main.cpp   # Server entry point
  md_client.cpp         # MD client entry point
  oe_client.cpp         # OE client entry point
  test_main.cpp         # Unit + integration tests
  ...

QandT.csv               # Sample historical quotes + trades
```

## Build (Windows)

Requires a C++23 compiler (GCC 12+ or MSVC) and Winsock (`ws2_32`).

### Using g++ (MSYS2 / MinGW)

```powershell
$inc = "-Iinclude"
$lib = @("src/protocol.cpp","src/frame_parser.cpp","src/tcp_frame_session.cpp","src/socket.cpp")

# Server
g++ -std=c++23 -Wall -Wextra -Wpedantic $inc src/slipstream_main.cpp src/md_session.cpp src/oe_session.cpp @lib -o slipstream.exe -lws2_32

# Clients
g++ -std=c++23 -Wall -Wextra -Wpedantic $inc src/md_client.cpp src/md_replay.cpp src/csv_reader.cpp @lib -o md_client.exe -lws2_32
g++ -std=c++23 -Wall -Wextra -Wpedantic $inc src/oe_client.cpp src/oe_replay.cpp src/csv_reader.cpp @lib -o oe_client.exe -lws2_32

# Tests
g++ -std=c++23 -Wall -Wextra -Wpedantic $inc src/test_main.cpp src/md_session.cpp src/oe_session.cpp src/md_replay.cpp src/oe_replay.cpp src/csv_reader.cpp @lib -o slipstream_tests.exe -lws2_32
```

### Using CMake

```powershell
cmake -B build
cmake --build build
```

## Run

Start the server first, then the clients in separate terminals.

**Terminal 1 — server**

```powershell
.\slipstream.exe --symbol SYNTH1 --md-port 14200 --oe-port 14300
```

**Terminal 2 — market data (quotes)**

```powershell
.\md_client.exe --csv QandT.csv --symbol SYNTH1 --port 14200 --max-quotes 10
```

**Terminal 3 — order entry (trades)**

```powershell
.\oe_client.exe --csv QandT.csv --symbol SYNTH1 --port 14300 --max-trades 5
```

Use `--max-quotes` / `--max-trades` for quick tests. Full CSV replay runs at **wall-clock speed** and can take hours.

## Run tests

```powershell
.\slipstream_tests.exe
```

Expected output includes:

```
Quote round-trip PASS
Trade round-trip PASS
...
MD listener connection PASS
OE listener connection PASS
```

## Wire protocol summary

All messages use a 4-byte little-endian header: `body_len`, `msg_type`, `version`.

| msg_type | Message | Body size |
|----------|---------|-----------|
| 1 | Quote | 44 bytes |
| 2 | Trade | 49 bytes |
| 3 | Heartbeat | 8 bytes |
| 4 | SessionControl | 9 bytes |
| 10 | NewOrder | 50 bytes |
| 11 | ExecReport | 30 bytes |

Prices are fixed-point integers scaled by 10,000 (e.g. `101.25` → `1012500`).

## CSV format

`QandT.csv` contains interleaved quote (`Q`) and trade (`T`) rows:

```
Timestamp,Type,Symbol,BidPrice,BidQty,AskPrice,AskQty,Price,Qty,Aggressor
09:30:00.215,Q,SYNTH1,101.23,175,101.25,150,,,
09:30:00.190,T,SYNTH2,,,,,248.53,65,B
```

Comment lines starting with `#` are skipped by the clients.

## Next steps

- M2: Rolling VWAP window + L1 top-of-book on the server
- M3: Decision engine (band trigger, participation cap, max quantity) driving real `A`/`R` NewOrder responses
- M4: Latency instrumentation and optional transport abstraction
