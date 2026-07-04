#include <catch2/catch_test_macros.hpp>

#include "fastbook/order_book.hpp"

using namespace fastbook;

TEST_CASE("market order fills across levels ignoring price, drops the remainder", "[order_types]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Sell, OrderType::Limit, 10100, 4, /*clientId=*/100});
    book.addOrder(Order{2, Side::Sell, OrderType::Limit, 10105, 3, /*clientId=*/200});

    Order incoming{3, Side::Buy, OrderType::Market, /*price=*/0, 10, /*clientId=*/300};
    auto trades = book.submitOrder(incoming);

    REQUIRE(trades.size() == 2);
    REQUIRE(trades[0].price == 10100);
    REQUIRE(trades[0].quantity == 4);
    REQUIRE(trades[1].price == 10105);
    REQUIRE(trades[1].quantity == 3);
    REQUIRE_FALSE(book.bestAsk().has_value()); // book emptied
    // Only 7 of the requested 10 were available -- the other 3 are simply
    // dropped, not resting anywhere: a Market order has no price to wait at.
}

TEST_CASE("IOC order fills what it can and cancels the remainder instead of resting", "[order_types]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10100, 3, /*clientId=*/100});

    Order incoming{2, Side::Sell, OrderType::IOC, 10100, 10, /*clientId=*/200};
    auto trades = book.submitOrder(incoming);

    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].quantity == 3);
    REQUIRE_FALSE(book.bestBid().has_value());
    REQUIRE_FALSE(book.bestAsk().has_value()); // remainder was canceled, not resting
}

TEST_CASE("FOK order with insufficient liquidity produces no trades and touches nothing", "[order_types]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10100, 3, /*clientId=*/100});

    Order incoming{2, Side::Sell, OrderType::FOK, 10100, 10, /*clientId=*/200};
    auto trades = book.submitOrder(incoming);

    REQUIRE(trades.empty());
    REQUIRE(book.bestBid().value() == 10100); // untouched
    REQUIRE_FALSE(book.bestAsk().has_value()); // FOK never rests, even on failure
}

TEST_CASE("FOK order with sufficient liquidity fills completely", "[order_types]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10105, 4, /*clientId=*/100});
    book.addOrder(Order{2, Side::Buy, OrderType::Limit, 10100, 6, /*clientId=*/200});

    Order incoming{3, Side::Sell, OrderType::FOK, 10100, 10, /*clientId=*/300};
    auto trades = book.submitOrder(incoming);

    REQUIRE(trades.size() == 2);
    REQUIRE(trades[0].quantity == 4);
    REQUIRE(trades[1].quantity == 6);
    REQUIRE_FALSE(book.bestBid().has_value()); // both levels fully consumed
}

TEST_CASE("FOK pre-check excludes self-trade quantity from available liquidity", "[order_types]") {
    OrderBook book;
    // Same clientId as the incoming FOK order -- doesn't count as real
    // liquidity, since self-trade prevention would cancel it, not match it.
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10100, 10, /*clientId=*/500});

    Order incoming{2, Side::Sell, OrderType::FOK, 10100, 10, /*clientId=*/500};
    auto trades = book.submitOrder(incoming);

    REQUIRE(trades.empty());
    REQUIRE(book.bestBid().value() == 10100); // untouched -- FOK correctly killed
}
