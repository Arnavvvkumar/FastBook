#pragma once

#include <list>

#include "fastbook/order.hpp"

namespace fastbook {

// All orders resting at exactly one price, in strict arrival order (FIFO) --
// this is the "time" half of price-time priority: the oldest order at a
// price always matches first.
//
// std::list, not std::vector: canceling an order that is neither the front
// nor the back (the common case) is O(1) given an iterator to it, because
// erasing a list node never moves any other node. The equivalent vector
// erase is O(n) -- every following element has to shift down one slot.
//
// Naive vs. real: std::list heap-allocates each node separately, so walking
// the queue means chasing scattered pointers -- bad for CPU cache locality.
// Real low-latency books typically back an intrusive linked list with a
// preallocated object pool instead. We're not doing that yet; it's a
// concrete optimization to measure and revisit once benchmarking (Phase 5)
// can show the actual cost, not a correctness requirement now.
class PriceLevel {
public:
    using OrderIterator = std::list<Order>::iterator;

    explicit PriceLevel(Price price) : price_(price) {}

    Price price() const { return price_; }
    Quantity totalQuantity() const { return totalQuantity_; }
    bool empty() const { return orders_.empty(); }

    // Total quantity at this level NOT belonging to `clientId` -- used by
    // FOK's pre-check, since self-trade prevention means same-client
    // quantity would be cancelled, not matched, so it isn't real liquidity.
    Quantity quantityAvailableTo(ClientId clientId) const {
        Quantity total = 0;
        for (const Order& o : orders_) {
            if (o.clientId != clientId) {
                total += o.quantity;
            }
        }
        return total;
    }

    // Joins the back of the queue: newest order, lowest time priority here.
    OrderIterator addOrder(Order order) {
        totalQuantity_ += order.quantity;
        orders_.push_back(order);
        return std::prev(orders_.end());
    }

    // O(1): see the class comment above for why this beats a vector.
    void cancelOrder(OrderIterator it) {
        totalQuantity_ -= it->quantity;
        orders_.erase(it);
    }

    Order& front() { return orders_.front(); }
    const Order& front() const { return orders_.front(); }

    void popFront() {
        totalQuantity_ -= orders_.front().quantity;
        orders_.pop_front();
    }

    // Reduces the front order's remaining quantity by `filled` (a partial or
    // full match) and keeps totalQuantity_ correct. Removes the order
    // entirely once its quantity reaches zero; otherwise it stays at the
    // front, keeping its time priority for the next match.
    OrderId fillFront(Quantity filled) {
        Order& o = orders_.front();
        OrderId id = o.id;
        o.quantity -= filled;
        totalQuantity_ -= filled;
        if (o.quantity == 0) {
            orders_.pop_front();
        }
        return id;
    }

private:
    Price price_;
    Quantity totalQuantity_ = 0;
    std::list<Order> orders_;
};

} // namespace fastbook
