# Order Matching Engine (C++20)

![CI](https://github.com/PetreCostin/cpp-order-matching-engine/actions/workflows/ci.yml/badge.svg)

A limit order book and matching engine like the core of a stock exchange. It matches buy and sell orders by **price-time priority**, supports limit, market and immediate-or-cancel orders, and handles about **5–6 million operations per second** on one core.

## Features

- **Price-time priority:** the best price fills first, and at the same price the oldest order fills first (FIFO)
- Order types: **Limit**, **Market**, **Immediate-or-Cancel**
- **O(1) cancel** through an order-id index that stores list iterators
- Reduce quantity without losing queue position. Increases are refused
- Validation: duplicate IDs, zero quantity and non-positive prices are rejected
- Depth snapshots (aggregated quantity and order count per level), best bid/ask, spread
- Interactive CLI, benchmark with a realistic order mix, tests run under AddressSanitizer and UBSan

## Example

```
$ ./build/matching_engine < examples/session.txt
RESTING qty=10
RESTING qty=5
RESTING qty=4
TRADE buy=4 sell=1 qty=10 price=101
RESTING qty=2
---------- ASKS ----------
       102         5  (1)
---------- BIDS ----------
       101         2  (1)
        99         4  (1)
spread=1
```

Commands: `BUY id qty price`, `SELL id qty price`, `IOC BUY|SELL id qty price`, `MARKET BUY|SELL id qty`, `CANCEL id`, `REDUCE id qty`, `BOOK [depth]`.

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/orderbook_benchmark 1000000
```

Debug build with sanitizers: `-DCMAKE_BUILD_TYPE=Debug -DOB_SANITIZE=ON -DOB_WARNINGS_AS_ERRORS=ON`.

## Performance

1,000,000 operations (70% limit, 25% cancel, 5% market), Release build, one thread:

| Metric | Result |
| --- | --- |
| Throughput | ~5.8M ops/sec |
| Latency p50 | ~180 ns |
| Latency p99 | ~770 ns |

These numbers come from one Linux machine. Your results will vary, so run the benchmark yourself.

## Design

```
OrderBook
 ├── bids_ : std::map<Price, std::list<Order>, std::greater<>>   best bid = begin()
 ├── asks_ : std::map<Price, std::list<Order>, std::less<>>      best ask = begin()
 └── index_: std::unordered_map<OrderId, {side, price, list iterator}>
```

- **Prices are integers (ticks).** Floating point can't represent 0.1 exactly, and an exchange can't afford rounding errors.
- **Sorted map of price levels.** Best price is `begin()`. Adding a new level is O(log L), where L is the number of levels.
- **`std::list` per level.** FIFO order, and iterators stay valid when other orders are removed. That makes O(1) cancel through the index possible.
- **Trades happen at the resting (maker) price**, as on real exchanges.
- Templated `match()` handles both sides of the book with one implementation.

Ideas for further optimization: an intrusive list with a memory pool instead of `std::list` (fewer allocations, better cache locality), a flat array of levels for a bounded price range, and lock-free queues to feed orders from network threads.

## Project layout

```
include/orderbook/   Order.hpp, OrderBook.hpp (public API)
src/                 OrderBook.cpp, main.cpp (CLI)
tests/               16 unit tests + a small header-only test framework
bench/               throughput and latency benchmark
```

## License

MIT
