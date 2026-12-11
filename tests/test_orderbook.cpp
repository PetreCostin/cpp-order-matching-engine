#include "orderbook/OrderBook.hpp"
#include "test_framework.hpp"

using namespace ob;

namespace {

Order limit(OrderId id, Side side, Quantity qty, Price price) {
    return Order{id, side, OrderType::Limit, price, qty};
}

Order market(OrderId id, Side side, Quantity qty) {
    return Order{id, side, OrderType::Market, 0, qty};
}

Order ioc(OrderId id, Side side, Quantity qty, Price price) {
    return Order{id, side, OrderType::ImmediateOrCancel, price, qty};
}

}  // namespace

TEST(non_crossing_orders_rest_and_set_best_prices) {
    OrderBook book;
    CHECK(book.add(limit(1, Side::Buy, 10, 99)).trades.empty());
    CHECK(book.add(limit(2, Side::Sell, 10, 101)).trades.empty());

    CHECK_EQ(*book.bestBid(), 99);
    CHECK_EQ(*book.bestAsk(), 101);
    CHECK_EQ(*book.spread(), 2);
    CHECK_EQ(book.orderCount(), 2u);
}

TEST(empty_book_has_no_prices) {
    OrderBook book;
    CHECK(!book.bestBid());
    CHECK(!book.bestAsk());
    CHECK(!book.spread());
}

TEST(full_match_executes_at_resting_price) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 10, 100));
    const auto result = book.add(limit(2, Side::Buy, 10, 105));

    CHECK_EQ(result.trades.size(), 1u);
    CHECK(result.trades[0] == (Trade{2, 1, 100, 10}));
    CHECK_EQ(result.restingQuantity, 0u);
    CHECK_EQ(book.orderCount(), 0u);
}

TEST(partial_fill_rests_the_remainder) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 4, 100));
    const auto result = book.add(limit(2, Side::Buy, 10, 100));

    CHECK_EQ(result.trades.size(), 1u);
    CHECK_EQ(result.trades[0].quantity, 4u);
    CHECK_EQ(result.restingQuantity, 6u);
    CHECK_EQ(*book.bestBid(), 100);
    CHECK(!book.bestAsk());
}

TEST(better_price_fills_first) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 5, 102));
    book.add(limit(2, Side::Sell, 5, 100));
    const auto result = book.add(limit(3, Side::Buy, 5, 105));

    CHECK_EQ(result.trades[0].sellId, 2u);
    CHECK_EQ(result.trades[0].price, 100);
}

TEST(same_price_fills_in_time_order) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 5, 100));
    book.add(limit(2, Side::Buy, 5, 100));
    const auto result = book.add(limit(3, Side::Sell, 7, 100));

    CHECK_EQ(result.trades.size(), 2u);
    CHECK(result.trades[0] == (Trade{1, 3, 100, 5}));
    CHECK(result.trades[1] == (Trade{2, 3, 100, 2}));
    CHECK_EQ(book.bidLevels(1)[0].quantity, 3u);
}

TEST(aggressive_order_sweeps_multiple_levels) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 2, 100));
    book.add(limit(2, Side::Sell, 3, 101));
    book.add(limit(3, Side::Sell, 4, 102));
    const auto result = book.add(limit(4, Side::Buy, 6, 101));

    CHECK_EQ(result.trades.size(), 2u);
    CHECK_EQ(result.trades[1].price, 101);
    CHECK_EQ(result.restingQuantity, 1u);
    CHECK_EQ(*book.bestBid(), 101);
    CHECK_EQ(*book.bestAsk(), 102);
}

TEST(market_order_takes_any_price_and_never_rests) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 3, 100));
    book.add(limit(2, Side::Buy, 3, 90));
    const auto result = book.add(market(3, Side::Sell, 10));

    CHECK_EQ(result.trades.size(), 2u);
    CHECK_EQ(result.trades[1].price, 90);
    CHECK_EQ(result.restingQuantity, 0u);
    CHECK(!book.contains(3));
    CHECK_EQ(book.orderCount(), 0u);
}

TEST(market_order_on_empty_book_does_nothing) {
    OrderBook book;
    const auto result = book.add(market(1, Side::Buy, 10));
    CHECK(result.accepted());
    CHECK(result.trades.empty());
    CHECK_EQ(book.orderCount(), 0u);
}

TEST(ioc_fills_what_it_can_and_cancels_the_rest) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 3, 100));
    book.add(limit(2, Side::Sell, 3, 105));
    const auto result = book.add(ioc(3, Side::Buy, 10, 100));

    CHECK_EQ(result.trades.size(), 1u);
    CHECK_EQ(result.trades[0].quantity, 3u);
    CHECK(!book.contains(3));
    CHECK_EQ(*book.bestAsk(), 105);
}

TEST(cancel_removes_order_and_empty_level) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 5, 100));
    book.add(limit(2, Side::Buy, 5, 99));

    CHECK(book.cancel(1));
    CHECK_EQ(*book.bestBid(), 99);
    CHECK(!book.cancel(1));
    CHECK(!book.cancel(42));
}

TEST(cancelled_order_is_skipped_by_matching) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 5, 100));
    book.add(limit(2, Side::Sell, 5, 100));
    book.cancel(1);
    const auto result = book.add(limit(3, Side::Buy, 5, 100));
    CHECK_EQ(result.trades[0].sellId, 2u);
}

TEST(reduce_keeps_time_priority_but_refuses_increase) {
    OrderBook book;
    book.add(limit(1, Side::Sell, 10, 100));
    book.add(limit(2, Side::Sell, 10, 100));

    CHECK(book.reduce(1, 4));
    CHECK(!book.reduce(1, 50));
    const auto result = book.add(limit(3, Side::Buy, 4, 100));
    CHECK_EQ(result.trades[0].sellId, 1u);
    CHECK(!book.contains(1));
}

TEST(reduce_to_zero_cancels) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 10, 100));
    CHECK(book.reduce(1, 0));
    CHECK(!book.contains(1));
}

TEST(invalid_orders_are_rejected) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 10, 100));

    CHECK(book.add(limit(1, Side::Buy, 10, 100)).reject == RejectReason::DuplicateId);
    CHECK(book.add(limit(2, Side::Buy, 0, 100)).reject == RejectReason::ZeroQuantity);
    CHECK(book.add(limit(3, Side::Buy, 10, 0)).reject == RejectReason::InvalidPrice);
    CHECK_EQ(book.orderCount(), 1u);
}

TEST(depth_snapshot_aggregates_levels) {
    OrderBook book;
    book.add(limit(1, Side::Buy, 5, 100));
    book.add(limit(2, Side::Buy, 7, 100));
    book.add(limit(3, Side::Buy, 1, 98));
    book.add(limit(4, Side::Buy, 1, 97));

    const auto levels = book.bidLevels(2);
    CHECK_EQ(levels.size(), 2u);
    CHECK(levels[0] == (LevelInfo{100, 12, 2}));
    CHECK(levels[1] == (LevelInfo{98, 1, 1}));
}

int main() {
    return mini_test::runAll();
}
