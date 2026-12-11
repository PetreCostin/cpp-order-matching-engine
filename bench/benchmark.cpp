// Throughput and latency benchmark with a realistic mix of order flow:
// 70% limit orders near the mid price, 25% cancels, 5% market orders.

#include "orderbook/OrderBook.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>

namespace {

struct Op {
    enum Kind { Add, Cancel } kind;
    ob::Order order;
};

std::vector<Op> generate(std::size_t count, std::uint32_t seed) {
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> pct(0, 99);
    std::uniform_int_distribution<int> offset(-50, 50);
    std::uniform_int_distribution<ob::Quantity> qty(1, 100);

    std::vector<Op> ops;
    ops.reserve(count);
    std::vector<ob::OrderId> live;
    ob::OrderId nextId = 1;

    for (std::size_t i = 0; i < count; ++i) {
        const int roll = pct(rng);
        if (roll < 25 && !live.empty()) {
            std::uniform_int_distribution<std::size_t> pick(0, live.size() - 1);
            const std::size_t idx = pick(rng);
            ops.push_back({Op::Cancel, ob::Order{live[idx], {}, {}, {}, {}}});
            live[idx] = live.back();
            live.pop_back();
            continue;
        }
        ob::Order order;
        order.id = nextId++;
        order.side = (rng() & 1) ? ob::Side::Buy : ob::Side::Sell;
        order.quantity = qty(rng);
        if (roll >= 95) {
            order.type = ob::OrderType::Market;
        } else {
            order.type = ob::OrderType::Limit;
            // Buyers bid a little below mid, sellers ask a little above, with overlap.
            const ob::Price mid = 10'000;
            order.price = mid + offset(rng) + (order.side == ob::Side::Buy ? -10 : 10);
            live.push_back(order.id);
        }
        ops.push_back({Op::Add, order});
    }
    return ops;
}

}  // namespace

int main(int argc, char** argv) {
    const std::size_t count = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1'000'000;
    const auto ops = generate(count, 42);
    using Clock = std::chrono::steady_clock;

    // Throughput run.
    {
        ob::OrderBook book;
        std::size_t trades = 0;
        const auto start = Clock::now();
        for (const Op& op : ops) {
            if (op.kind == Op::Add) {
                trades += book.add(op.order).trades.size();
            } else {
                book.cancel(op.order.id);
            }
        }
        const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
        std::cout << "operations:   " << count << '\n'
                  << "trades:       " << trades << '\n'
                  << "elapsed:      " << seconds * 1e3 << " ms\n"
                  << "throughput:   " << static_cast<long long>(static_cast<double>(count) / seconds)
                  << " ops/sec\n";
    }

    // Latency run: time every operation individually.
    {
        ob::OrderBook book;
        std::vector<double> nanos;
        nanos.reserve(count);
        for (const Op& op : ops) {
            const auto t0 = Clock::now();
            if (op.kind == Op::Add) {
                book.add(op.order);
            } else {
                book.cancel(op.order.id);
            }
            nanos.push_back(std::chrono::duration<double, std::nano>(Clock::now() - t0).count());
        }
        std::sort(nanos.begin(), nanos.end());
        auto pct = [&](double p) {
            const auto last = static_cast<double>(nanos.size() - 1);
            return nanos[static_cast<std::size_t>(p * last)];
        };
        std::cout << "latency p50:  " << pct(0.50) << " ns\n"
                  << "latency p99:  " << pct(0.99) << " ns\n"
                  << "latency p999: " << pct(0.999) << " ns\n";
    }
    return 0;
}
