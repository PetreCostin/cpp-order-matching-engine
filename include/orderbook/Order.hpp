#pragma once

#include <cstdint>
#include <string_view>

namespace ob {

using OrderId = std::uint64_t;
using Price = std::int64_t;     // integer ticks (e.g. cents) - never floating point
using Quantity = std::uint64_t;

enum class Side { Buy, Sell };

enum class OrderType {
    Limit,              // rests on the book if not fully filled
    Market,             // takes any price, never rests
    ImmediateOrCancel,  // fills what it can at its limit price, the rest is cancelled
};

struct Order {
    OrderId id{};
    Side side{};
    OrderType type{OrderType::Limit};
    Price price{};       // ignored for market orders
    Quantity quantity{}; // remaining quantity
};

struct Trade {
    OrderId buyId{};
    OrderId sellId{};
    Price price{};
    Quantity quantity{};

    bool operator==(const Trade&) const = default;
};

constexpr std::string_view toString(Side side) {
    return side == Side::Buy ? "BUY" : "SELL";
}

}  // namespace ob
