# FastBook

A C++20 limit order book and matching engine, benchmarked against real
historical trade data. Built as a learning project for quant developer / HFT
systems interview prep — see [docs/DESIGN.md](docs/DESIGN.md) for the
reasoning behind every non-obvious decision, and the "known limitations"
section below for what's deliberately not production-grade yet.

**[Live interactive demo](https://arnavvvkumar.github.io/FastBook/)** — the
real C++ matching engine compiled to WebAssembly, running in your browser.
Submit orders and watch the book update live ([source](wasm/)).

## Benchmark results

**Methodology:** 15 independent trials. Each trial replays the same 20,000
real BTC/USDT trades from Binance ([data/](data/)) as IOC orders against a
freshly seeded order book, timing every single `submitOrder` call
individually with `std::chrono::steady_clock`. Percentiles are nearest-rank
over each trial's ~20,000 latencies; the numbers below are the mean and
standard deviation *across* the 15 trials, not a single run.

| Metric | Mean | Std. dev. | What it means |
|---|---|---|---|
| p50 (median) | 0.52 us | 0.04 us | the typical order |
| p99 | 1.47 us | 0.32 us | slowest 1% |
| p99.9 | 7.65 us | 3.52 us | slowest 0.1% |
| Throughput | ~1.30M ops/sec | ~101K ops/sec | orders processed per second |

**The finding that matters more than any single number:** the median is
stable run to run (std. dev is 8% of the mean), but the tail is not (p99.9's
std. dev is 46% of its mean, and the single worst order observed across all
trials was 779 us — over 1,000x the median). Averaging away that instability
would hide the exact thing a real trading system needs to know about its own
worst-case behavior. See [docs/DESIGN.md](docs/DESIGN.md#benchmark-methodology)
for why we report it this way instead of one number from one run.

Reproduce it yourself: `./build/fastbook_benchmark data/BTCUSDT-trades-sample.csv 15`

## What FastBook is

- A price-time-priority limit order book: bids sorted descending, asks
  ascending, FIFO time priority within each price level.
- A matching engine supporting Limit, Market, IOC, and FOK orders, with
  self-trade prevention.
- A replay harness that feeds real historical exchange data through the
  engine ([tools/replay_main.cpp](tools/replay_main.cpp)).
- A benchmark harness reporting latency percentiles and throughput with
  cross-trial stability, not single-run numbers
  ([tools/benchmark_main.cpp](tools/benchmark_main.cpp)).
- 19 test cases / 2,682 assertions, split between example-based unit tests
  and property-based tests that check invariants (e.g. "the book never
  crosses") across 2,000 randomly generated orders each.

## Architecture at a glance

| File | What it holds |
|---|---|
| [include/fastbook/types.hpp](include/fastbook/types.hpp) | `Price`, `Quantity`, `OrderId`, `ClientId`, `Side`, `OrderType` |
| [include/fastbook/order.hpp](include/fastbook/order.hpp) | The `Order` struct |
| [include/fastbook/price_level.hpp](include/fastbook/price_level.hpp) | FIFO queue of orders resting at one price |
| [include/fastbook/order_book.hpp](include/fastbook/order_book.hpp) | Bid/ask price levels, matching logic, self-trade prevention |
| [include/fastbook/trade.hpp](include/fastbook/trade.hpp) | The `Trade` record a match produces |
| [tools/](tools) | Replay and benchmark executables |
| [tests/](tests) | Catch2 unit + property-based tests |

Full rationale for every data structure and algorithm choice is in
[docs/DESIGN.md](docs/DESIGN.md) — this README stays high-level on purpose.

## Known limitations (naive vs. real)

This is a learning project, not a production system. Specifically not done:

- **No lock-free concurrency yet.** Everything is single-threaded. The
  planned stretch goal is a lock-free SPSC queue between a matching thread
  and a market-data-dissemination thread.
- **`std::list`/`std::map`, not intrusive lists or a tick-indexed array.**
  Real low-latency books avoid per-order heap allocation and tree lookups
  entirely; we haven't measured whether it's worth the complexity here yet.
- **Only a trade tape for replay, not a full depth feed.** We replay real
  trade *executions* against synthetic seeded liquidity, because a full
  order-by-order depth feed (every add/cancel/modify) is generally paid or
  license-restricted, not freely public. See [data/README.md](data/README.md).
- **One self-trade-prevention mode** ("cancel resting"), not the several
  modes (cancel new, cancel both, decrement both) real venues offer.
- **Percentiles are nearest-rank, not interpolated**, and per-order timing
  includes the overhead of calling the clock itself inside the hot loop.

## Building and running

Requires MSVC (or another C++20 compiler), CMake, and Ninja.
[scripts/dev-env.sh](scripts/dev-env.sh) sets up the MSVC environment
variables on Windows if you're building from Git Bash.

```bash
source scripts/dev-env.sh   # Windows/MSVC only
cmake -S . -B build
cmake --build build

ctest --test-dir build --output-on-failure     # run all tests
./build/fastbook_replay data/BTCUSDT-trades-sample.csv        # replay real data
./build/fastbook_benchmark data/BTCUSDT-trades-sample.csv 15  # benchmark, 15 trials
```

## Roadmap

Phases 0-5 (setup, core data structures, matching, testing, replay,
benchmarking) are done. Remaining, in order: a proper architecture write-up
of trade-offs not yet documented, then — stretch goal only — a lock-free
SPSC queue exploring memory ordering and false sharing between a matching
thread and a market-data thread.
