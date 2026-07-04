#include <catch2/catch_test_macros.hpp>

#include "fastbook/order_book.hpp"

using namespace fastbook;

TEST_CASE("best bid is the highest resting buy price", "[order_book]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});
    book.addOrder(Order{2, Side::Buy, OrderType::Limit, 10050, 3});

    REQUIRE(book.bestBid().value() == 10050);
}

TEST_CASE("best ask is the lowest resting sell price", "[order_book]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Sell, OrderType::Limit, 10100, 5});
    book.addOrder(Order{2, Side::Sell, OrderType::Limit, 10075, 3});

    REQUIRE(book.bestAsk().value() == 10075);
}

TEST_CASE("canceling the last order at a price level removes the level", "[order_book]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});

    REQUIRE(book.bestBid().has_value());
    REQUIRE(book.cancelOrder(1));
    REQUIRE_FALSE(book.bestBid().has_value());
}

TEST_CASE("canceling an unknown order id returns false", "[order_book]") {
    OrderBook book;
    REQUIRE_FALSE(book.cancelOrder(999));
}

TEST_CASE("topBids/topAsks return levels best-first, capped at the requested count", "[order_book]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});
    book.addOrder(Order{2, Side::Buy, OrderType::Limit, 10050, 3});
    book.addOrder(Order{3, Side::Buy, OrderType::Limit, 10025, 7});

    auto top = book.topBids(2);
    REQUIRE(top.size() == 2);
    REQUIRE(top[0] == std::make_pair(Price{10050}, Quantity{3}));
    REQUIRE(top[1] == std::make_pair(Price{10025}, Quantity{7}));
}
