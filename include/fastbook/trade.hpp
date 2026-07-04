#pragma once

#include "fastbook/types.hpp"

namespace fastbook {

// A completed match. `price` is always the resting order's price, never the
// incoming (aggressive) order's -- the order that was already waiting sets
// the price, the arriving order simply accepts it.
struct Trade {
    OrderId buyOrderId;
    OrderId sellOrderId;
    Price price;
    Quantity quantity;
};

} // namespace fastbook
