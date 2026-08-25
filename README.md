# Slipstream

A single-instrument **execution backtesting engine** in C++ (GetCracked GC-DEV-04). Slipstream replays historical market data from `QandT.csv`, maintains a binary GCMD/1 + GCOE/1 wire protocol, and validates firm trades against a rolling VWAP benchmark with risk controls.

## What it does

Slipstream simulates a trading firm's **execution layer**:

- **MD client** replays **quotes and market trades** (the consolidated feed)
- **OE client** replays **firm trades** (what your desk executed)
- **Slipstream server** maintains an L1 book + rolling VWAP, decides accept/reject, and prints an execution report

This is **execution backtesting**, not a live trading bot.

## Milestone status

| Milestone | Description | Status |
|-----------|-------------|--------|
| **M1** | Codecs, frame parser, CSV replay clients | Complete |
| **M2** | Rolling VWAP, L1 book, full server logic | Complete |
| **M3** | Decision engine, accept/reject NewOrder path | Complete |
| **M4** | Latency metrics, transport seam | Complete (TCP default) |

## Decision rules

For each firm trade on the OE channel:

1. **Warm-up** — reject until one full VWAP window has elapsed **and** at least 10 quotes received
2. **Band trigger** — buy only if `best_ask ≤ VWAP × (1 − band)`; sell only if `best_bid ≥ VWAP × (1 + band)`
3. **Max quantity** — single trade size ≤ `--max-quantity` (default 500)
4. **Participation cap** — cumulative executed qty ≤ cap × market volume (default 15%)
5. **HALT** — console `halt` rejects all trades until `open`

## Project layout

```
include/
  protocol.hpp            # Message structs + encode/decode API
  slipstream_engine.hpp   # L1 book + VWAP + decision engine
  rolling_vwap.hpp        # O(1) trailing window VWAP
  server_control.hpp      # HALT/OPEN/CLOSE broadcast
  feed_transport.hpp      # M4 transport interface (TCP default)
  ...

src/
  slipstream_main.cpp     # Server entry point + execution report
  md_client.cpp           # MD client entry point
  oe_client.cpp           # OE client entry point
  test_main.cpp           # Unit + integration tests
```

## Build (Windows)

Requires C++23 (GCC 12+ or MSVC) and Winsock (`ws2_32`).

### CMake

```powershell
cmake -B build
cmake --build build
```

Binaries land in `build/` (or `build/Debug/` with MSVC).

## Run

Start the server first, then clients in separate terminals.

**Terminal 1 — server**

```powershell
.\build\slipstream.exe --symbol SYNTH1 --md-port 14200 --oe-port 14300 `
  --max-quantity 500 --participation-cap 0.15 --vwap-window-ms 30000 --band-bps 25.5
```

Console commands while running: `halt`, `open`, `close`, `quit`

**Terminal 2 — market data (quotes + market trades)**

```powershell
.\build\md_client.exe --csv QandT.csv --symbol SYNTH1 --port 14200 --max-events 50
```

**Terminal 3 — order entry (firm trades)**

```powershell
.\build\oe_client.exe --csv QandT.csv --symbol SYNTH1 --port 14300 --max-trades 20
```

Use `--max-events` / `--max-trades` for quick tests. Full CSV replay runs at **wall-clock speed**.

On shutdown the server prints an execution report:

```
=== SLIPSTREAM EXECUTION REPORT ===
symbol SYNTH1
market qty ...
executed qty ...
avg fill price ...
session VWAP ...
slippage vs VWAP ... bps (favorable/unfavorable)
participation ...% (cap 15%)
tick-to-order p50 ... us
tick-to-order p99 ... us
tick-to-order p99.9 ... us
```

## Run tests

```powershell
.\build\slipstream_tests.exe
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

`QandT.csv` contains interleaved quote (`Q`) and trade (`T`) rows. The MD client replays both; the OE client replays firm `T` rows for the chosen symbol.

Comment lines starting with `#` are skipped.
