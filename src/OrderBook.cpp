#include "orderbook/OrderBook.hpp"

#include <algorithm>
#include <iterator>

namespace ob {

AddResult OrderBook::add(const Order& input) {
    AddResult result;
    if (input.quantity == 0) {
        result.reject = RejectReason::ZeroQuantity;
        return result;
    }
    if (index_.contains(input.id)) {
        result.reject = RejectReason::DuplicateId;
        return result;
    }
    if (input.type != OrderType::Market && input.price <= 0) {
        result.reject = RejectReason::InvalidPrice;
        return result;
    }

    Order order = input;
    if (order.side == Side::Buy) {
        match(order, asks_, result.trades);
    } else {
        match(order, bids_, result.trades);
    }

    // Only limit orders rest. Market and IOC leftovers are discarded.
    if (order.quantity > 0 && order.type == OrderType::Limit) {
        rest(order);
        result.restingQuantity = order.quantity;
    }
    return result;
}

template <typename Book>
void OrderBook::match(Order& incoming, Book& opposite, std::vector<Trade>& trades) {
    while (incoming.quantity > 0 && !opposite.empty()) {
        auto levelIt = opposite.begin();  // best opposite price
        const Price levelPrice = levelIt->first;

        if (incoming.type != OrderType::Market) {
            const bool crosses = incoming.side == Side::Buy ? levelPrice <= incoming.price
                                                             : levelPrice >= incoming.price;
            if (!crosses) {
                break;
            }
        }

        Level& level = levelIt->second;
        while (incoming.quantity > 0 && !level.empty()) {
            Order& resting = level.front();
            const Quantity filled = std::min(incoming.quantity, resting.quantity);
            const bool incomingIsBuy = incoming.side == Side::Buy;

            // Trades execute at the resting order's price (the maker's price).
            trades.push_back(Trade{
                incomingIsBuy ? incoming.id : resting.id,
                incomingIsBuy ? resting.id : incoming.id,
                levelPrice,
                filled,
            });

            incoming.quantity -= filled;
            resting.quantity -= filled;
            if (resting.quantity == 0) {
                index_.erase(resting.id);
                level.pop_front();
            }
        }

        if (level.empty()) {
            opposite.erase(levelIt);
        }
    }
}

void OrderBook::rest(const Order& order) {
    auto insert = [&](auto& book) {
        Level& level = book[order.price];
        level.push_back(order);
        index_.emplace(order.id, Location{order.side, order.price, std::prev(level.end())});
    };
    if (order.side == Side::Buy) {
        insert(bids_);
    } else {
        insert(asks_);
    }
}

template <typename Book>
void OrderBook::eraseFrom(Book& book, const Location& location) {
    auto levelIt = book.find(location.price);
    levelIt->second.erase(location.position);
    if (levelIt->second.empty()) {
        book.erase(levelIt);
    }
}

bool OrderBook::cancel(OrderId id) {
    auto found = index_.find(id);
    if (found == index_.end()) {
        return false;
    }
    const Location location = found->second;
    if (location.side == Side::Buy) {
        eraseFrom(bids_, location);
    } else {
        eraseFrom(asks_, location);
    }
    index_.erase(found);
    return true;
}

bool OrderBook::reduce(OrderId id, Quantity newQuantity) {
    auto found = index_.find(id);
    if (found == index_.end()) {
        return false;
    }
    if (newQuantity == 0) {
        return cancel(id);
    }
    Order& order = *found->second.position;
    if (newQuantity >= order.quantity) {
        return false;
    }
    order.quantity = newQuantity;
    return true;
}

std::optional<Price> OrderBook::bestBid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

std::optional<Price> OrderBook::spread() const {
    const auto bid = bestBid();
    const auto ask = bestAsk();
    if (!bid || !ask) {
        return std::nullopt;
    }
    return *ask - *bid;
}

template <typename Book>
std::vector<LevelInfo> OrderBook::snapshot(const Book& book, std::size_t depth) {
    std::vector<LevelInfo> out;
    out.reserve(std::min(depth, book.size()));
    for (const auto& [price, level] : book) {
        if (out.size() == depth) {
            break;
        }
        LevelInfo info{price, 0, level.size()};
        for (const Order& order : level) {
            info.quantity += order.quantity;
        }
        out.push_back(info);
    }
    return out;
}

std::vector<LevelInfo> OrderBook::bidLevels(std::size_t depth) const {
    return snapshot(bids_, depth);
}

std::vector<LevelInfo> OrderBook::askLevels(std::size_t depth) const {
    return snapshot(asks_, depth);
}

}  // namespace ob
