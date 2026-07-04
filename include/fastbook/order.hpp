#pragma once

#include "fastbook/types.hpp"

namespace fastbook {

// A single resting order. `quantity` is the REMAINING unfilled amount --
// Phase 2 matching will shrink it as fills happen, rather than us tracking
// original size and filled-so-far separately.
struct Order {
    OrderId id;
    Side side;
    OrderType type;
    Price price;
    Quantity quantity;
    ClientId clientId;
};

} // namespace fastbook
