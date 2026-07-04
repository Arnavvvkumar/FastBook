#include <catch2/catch_test_macros.hpp>

#include "fastbook/order_book.hpp"

using namespace fastbook;

TEST_CASE("limit sell order walks the bid book across multiple price levels", "[matching]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10125, 5, /*clientId=*/100});
    book.addOrder(Order{2, Side::Buy, OrderType::Limit, 10120, 10, /*clientId=*/200});
    book.addOrder(Order{3, Side::Buy, OrderType::Limit, 10115, 6, /*clientId=*/300});

    Order incoming{4, Side::Sell, OrderType::Limit, 10120, 8, /*clientId=*/400};
    auto trades = book.submitLimitOrder(incoming);

    REQUIRE(trades.size() == 2);
    REQUIRE(trades[0].price == 10125);
    REQUIRE(trades[0].quantity == 5);
    REQUIRE(trades[1].price == 10120);
    REQUIRE(trades[1].quantity == 3);

    // Level 10125 was fully consumed and removed; 10120 has 7 left resting.
    REQUIRE(book.bestBid().value() == 10120);
}

TEST_CASE("unfilled remainder of a limit order rests in the book", "[matching]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10100, 3, /*clientId=*/100});

    Order incoming{2, Side::Sell, OrderType::Limit, 10100, 10, /*clientId=*/200};
    auto trades = book.submitLimitOrder(incoming);

    REQUIRE(trades.size() == 1);
    REQUIRE(trades[0].quantity == 3);
    REQUIRE(book.bestAsk().value() == 10100); // remaining 7 now rests as an ask
}

TEST_CASE("self-trade prevention cancels the resting order instead of matching", "[matching]") {
    OrderBook book;
    book.addOrder(Order{1, Side::Buy, OrderType::Limit, 10100, 5, /*clientId=*/100});

    Order incoming{2, Side::Sell, OrderType::Limit, 10100, 5, /*clientId=*/100};
    auto trades = book.submitLimitOrder(incoming);

    REQUIRE(trades.empty());
    REQUIRE_FALSE(book.bestBid().has_value()); // resting order was cancelled
    REQUIRE(book.bestAsk().value() == 10100);  // incoming order rests instead
}
