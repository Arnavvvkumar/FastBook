#include <catch2/catch_test_macros.hpp>

#include "fastbook/types.hpp"

TEST_CASE("core types are fixed-width, not floating point", "[types]") {
    REQUIRE(sizeof(fastbook::Price) == 8);
    REQUIRE(sizeof(fastbook::Quantity) == 8);
    REQUIRE(sizeof(fastbook::OrderId) == 8);
}

TEST_CASE("Side and OrderType enums are distinct values", "[types]") {
    REQUIRE(fastbook::Side::Buy != fastbook::Side::Sell);
    REQUIRE(fastbook::OrderType::Limit != fastbook::OrderType::Market);
}
