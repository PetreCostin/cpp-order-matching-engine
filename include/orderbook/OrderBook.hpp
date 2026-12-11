#pragma once

#include "orderbook/Order.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace ob {

/// Aggregated view of one price level.
struct LevelInfo {
    Price price{};
    Quantity quantity{};
    std::size_t orders{};

    bool operator==(const LevelInfo&) const = default;
};

enum class RejectReason { None, DuplicateId, ZeroQuantity, InvalidPrice };

struct AddResult {
    RejectReason reject{RejectReason::None};
    std::vector<Trade> trades;
    Quantity restingQuantity{};  // quantity left on the book after matching

    [[nodiscard]] bool accepted() const { return reject == RejectReason::None; }
};

/// A limit order book with price-time priority matching.
///
/// Complexity (N = orders, L = price levels):
///   add     O(log L) to find/create the level + O(1) per fill
///   cancel  O(1) lookup through the id index + O(log L) to drop an empty level
///   best    O(1)
class OrderBook {
public:
    AddResult add(const Order& order);
    bool cancel(OrderId id);
    /// Lowers an order's quantity while keeping its place in the queue.
    /// Increases are refused: they would unfairly keep time priority.
    bool reduce(OrderId id, Quantity newQuantity);

    [[nodiscard]] std::optional<Price> bestBid() const;
    [[nodiscard]] std::optional<Price> bestAsk() const;
    [[nodiscard]] std::optional<Price> spread() const;

    [[nodiscard]] std::vector<LevelInfo> bidLevels(std::size_t depth) const;
    [[nodiscard]] std::vector<LevelInfo> askLevels(std::size_t depth) const;

    [[nodiscard]] std::size_t orderCount() const { return index_.size(); }
    [[nodiscard]] bool contains(OrderId id) const { return index_.contains(id); }

private:
    using Level = std::list<Order>;  // FIFO queue: front = oldest = first to fill
    using BidBook = std::map<Price, Level, std::greater<>>;  // highest price first
    using AskBook = std::map<Price, Level, std::less<>>;     // lowest price first

    struct Location {
        Side side;
        Price price;
        Level::iterator position;
    };

    template <typename Book>
    void match(Order& incoming, Book& opposite, std::vector<Trade>& trades);

    template <typename Book>
    static std::vector<LevelInfo> snapshot(const Book& book, std::size_t depth);

    template <typename Book>
    void eraseFrom(Book& book, const Location& location);

    void rest(const Order& order);

    BidBook bids_;
    AskBook asks_;
    std::unordered_map<OrderId, Location> index_;
};

}  // namespace ob
