#include <random>

#include <catch2/catch_test_macros.hpp>

#include "fastbook/order_book.hpp"

using namespace fastbook;

// Fixed seed, not a truly random one: if this ever fails, we need to be able
// to run the exact same sequence of orders again to debug it. A different
// seed every run would make failures impossible to reproduce.
TEST_CASE("the book never crosses, across 2000 random orders", "[properties]") {
    std::mt19937 rng(42);
    std::uniform_int_distribution<Price> priceDist(9900, 10100);
    std::uniform_int_distribution<Quantity> qtyDist(1, 20);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> typeDist(0, 1);
    std::uniform_int_distribution<int> clientDist(1, 5);

    OrderBook book;
    for (int i = 0; i < 2000; ++i) {
        Order order{
            static_cast<OrderId>(i + 1),
            sideDist(rng) == 0 ? Side::Buy : Side::Sell,
            typeDist(rng) == 0 ? OrderType::Limit : OrderType::Market,
            priceDist(rng),
            qtyDist(rng),
            static_cast<ClientId>(clientDist(rng)),
        };
        book.submitOrder(order);

        // The property: if both sides have resting orders, the best bid
        // must be strictly below the best ask. Anything else means two
        // sides that should have traded with each other are instead both
        // just sitting there -- a real matching bug.
        auto bid = book.bestBid();
        auto ask = book.bestAsk();
        if (bid.has_value() && ask.has_value()) {
            REQUIRE(bid.value() < ask.value());
        }
    }
}

TEST_CASE("no order ever fills for more than it asked for, across 2000 random orders", "[properties]") {
    std::mt19937 rng(7);
    std::uniform_int_distribution<Price> priceDist(9900, 10100);
    std::uniform_int_distribution<Quantity> qtyDist(1, 20);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> clientDist(1, 5);

    OrderBook book;
    for (int i = 0; i < 2000; ++i) {
        Order order{
            static_cast<OrderId>(i + 1),
            sideDist(rng) == 0 ? Side::Buy : Side::Sell,
            OrderType::Limit,
            priceDist(rng),
            qtyDist(rng),
            static_cast<ClientId>(clientDist(rng)),
        };
        Quantity requested = order.quantity;
        auto trades = book.submitOrder(order);

        Quantity filled = 0;
        for (const auto& trade : trades) {
            filled += trade.quantity;
        }
        REQUIRE(filled <= requested);
    }
}
