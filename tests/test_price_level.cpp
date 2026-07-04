#include <catch2/catch_test_macros.hpp>

#include "fastbook/price_level.hpp"

using namespace fastbook;

TEST_CASE("PriceLevel maintains FIFO order and running quantity", "[price_level]") {
    PriceLevel level(10000);
    level.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});
    level.addOrder(Order{2, Side::Buy, OrderType::Limit, 10000, 7});

    REQUIRE(level.totalQuantity() == 12);
    REQUIRE(level.front().id == 1); // oldest order has time priority
}

TEST_CASE("PriceLevel cancel removes only the targeted order", "[price_level]") {
    PriceLevel level(10000);
    auto itA = level.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});
    level.addOrder(Order{2, Side::Buy, OrderType::Limit, 10000, 7});

    level.cancelOrder(itA);

    REQUIRE(level.totalQuantity() == 7);
    REQUIRE(level.front().id == 2);
}

TEST_CASE("PriceLevel popFront removes the oldest order", "[price_level]") {
    PriceLevel level(10000);
    level.addOrder(Order{1, Side::Buy, OrderType::Limit, 10000, 5});
    level.addOrder(Order{2, Side::Buy, OrderType::Limit, 10000, 7});

    level.popFront();

    REQUIRE(level.totalQuantity() == 7);
    REQUIRE(level.front().id == 2);
}
