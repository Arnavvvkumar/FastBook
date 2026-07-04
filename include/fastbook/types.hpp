#pragma once

#include <cstdint>

namespace fastbook {

// Prices are fixed-point integers, NOT floating point. A price of "101.25"
// is represented as the integer 10125 at a scale we define elsewhere (e.g.
// ticks, or hundredths of a cent) rather than the double 101.25. See the
// Phase 0 discussion for why: binary floating point cannot exactly represent
// most decimal fractions, so two prices that "should" be equal can compare
// unequal, which is unacceptable when correctness of order matching depends
// on exact price comparisons.
using Price = int64_t;

using Quantity = int64_t;

// Monotonically increasing, always positive, and needs enough range that a
// busy exchange never wraps around during a trading session.
using OrderId = uint64_t;

// Identifies which participant/account an order belongs to -- distinct from
// OrderId, since one client submits many orders. Needed for self-trade
// prevention: matching an order against another resting order from the same
// client.
using ClientId = uint64_t;

enum class Side : uint8_t {
    Buy,
    Sell,
};

enum class OrderType : uint8_t {
    Limit,
    Market,
    IOC,   // Immediate-Or-Cancel
    FOK,   // Fill-Or-Kill
};

} // namespace fastbook
