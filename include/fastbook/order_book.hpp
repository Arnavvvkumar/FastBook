#pragma once

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "fastbook/price_level.hpp"
#include "fastbook/trade.hpp"

namespace fastbook {

// Where a resting order lives, so cancelOrder(id) never has to scan a price
// level's order queue looking for it.
struct OrderLocation {
    Side side;
    Price price;
    PriceLevel::OrderIterator iterator;
};

class OrderBook {
public:
    // Inserts a resting limit order directly into the book. This does NOT
    // check whether it crosses the opposite side -- deciding that and
    // executing the resulting trade is matching logic, which is Phase 2.
    // Phase 1 only has to prove the book is correctly organized and
    // correctly prioritized for Phase 2 to match against.
    void addOrder(const Order& order) {
        // bids_ and asks_ are different C++ types (different comparator
        // template argument), so we can't point one variable at "whichever
        // side" the way a Python/TS dict-of-either would let us -- we branch
        // and repeat the two lines per side instead.
        //
        // try_emplace, not levels[price]: PriceLevel has no default
        // constructor (a price level without a price is meaningless), and
        // try_emplace only constructs the value if the key is actually
        // missing, passing `order.price` straight to PriceLevel's ctor.
        PriceLevel::OrderIterator orderIt;
        if (order.side == Side::Buy) {
            auto [it, _] = bids_.try_emplace(order.price, order.price);
            orderIt = it->second.addOrder(order);
        } else {
            auto [it, _] = asks_.try_emplace(order.price, order.price);
            orderIt = it->second.addOrder(order);
        }
        locations_.emplace(order.id, OrderLocation{order.side, order.price, orderIt});
    }

    // O(1) average: hash lookup by id, then O(1) list erase via the stored
    // iterator -- no scanning any price level's order queue.
    bool cancelOrder(OrderId id) {
        auto found = locations_.find(id);
        if (found == locations_.end()) {
            return false;
        }
        const OrderLocation loc = found->second;
        if (loc.side == Side::Buy) {
            auto levelIt = bids_.find(loc.price);
            levelIt->second.cancelOrder(loc.iterator);
            if (levelIt->second.empty()) {
                bids_.erase(levelIt);
            }
        } else {
            auto levelIt = asks_.find(loc.price);
            levelIt->second.cancelOrder(loc.iterator);
            if (levelIt->second.empty()) {
                asks_.erase(levelIt);
            }
        }
        locations_.erase(found);
        return true;
    }

    // Dispatches to the right matching behavior for the order's type. All
    // four share the same underlying matchAgainst() walk; they differ only
    // in which levels count as crossable and what happens to any quantity
    // left unfilled afterward.
    std::vector<Trade> submitOrder(Order order) {
        switch (order.type) {
            case OrderType::Limit:  return submitLimitOrder(order);
            case OrderType::Market: return submitMarketOrder(order);
            case OrderType::IOC:    return submitIOCOrder(order);
            case OrderType::FOK:    return submitFOKOrder(order);
        }
        return {};
    }

    // Any quantity left over after matching becomes a new resting order --
    // this is the one order type that ever waits in the book.
    std::vector<Trade> submitLimitOrder(Order order) {
        auto trades = matchAtOrBetter(order);
        if (order.quantity > 0) {
            addOrder(order);
        }
        return trades;
    }

    // Takes whatever's available right now regardless of price, then drops
    // whatever's left unfilled -- there's no price to wait at, so it never
    // rests. `order.price` is ignored entirely.
    std::vector<Trade> submitMarketOrder(Order order) {
        std::vector<Trade> trades;
        auto alwaysCrosses = [](Price) { return true; };
        if (order.side == Side::Buy) {
            matchAgainst(asks_, order, trades, alwaysCrosses);
        } else {
            matchAgainst(bids_, order, trades, alwaysCrosses);
        }
        return trades;
    }

    // Same crossing rule as Limit (only matches at its price or better), but
    // never rests: whatever's unfilled after the immediate attempt is
    // canceled, not queued. Used to avoid leaving resting exposure.
    std::vector<Trade> submitIOCOrder(Order order) {
        return matchAtOrBetter(order);
    }

    // All-or-nothing: must fill completely right now or nothing happens at
    // all. Requires a read-only pre-check (canFullyFill) before touching the
    // book, since our matching loop can't be undone once it starts canceling
    // and filling resting orders.
    std::vector<Trade> submitFOKOrder(Order order) {
        bool fillable = (order.side == Side::Buy)
            ? canFullyFill(asks_, order, [&](Price restingPrice) { return order.price >= restingPrice; })
            : canFullyFill(bids_, order, [&](Price restingPrice) { return order.price <= restingPrice; });
        if (!fillable) {
            return {}; // kill: no trades, book untouched
        }
        // The pre-check guarantees this fully fills, so nothing is left to rest.
        return matchAtOrBetter(order);
    }

    // bids_ sorts descending (std::greater<Price>), so the highest resting
    // buy price is always the first element -- an O(1) peek, not a scan.
    std::optional<Price> bestBid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }

    // asks_ sorts ascending (std::map's default), so the lowest resting
    // sell price is likewise always the first element.
    std::optional<Price> bestAsk() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }

    // Read-only depth ladder for display purposes (e.g. a UI showing the
    // top N levels on each side) -- not used by matching itself.
    std::vector<std::pair<Price, Quantity>> topBids(int count) const {
        return topLevels(bids_, count);
    }

    std::vector<std::pair<Price, Quantity>> topAsks(int count) const {
        return topLevels(asks_, count);
    }

private:
    template <typename LevelsMap>
    static std::vector<std::pair<Price, Quantity>> topLevels(const LevelsMap& levels, int count) {
        std::vector<std::pair<Price, Quantity>> result;
        for (const auto& [price, level] : levels) {
            if (static_cast<int>(result.size()) >= count) break;
            result.emplace_back(price, level.totalQuantity());
        }
        return result;
    }


    // Limit and IOC use the exact same crossing rule (only match at the
    // order's price or better) -- they differ only in what their caller does
    // with any quantity left over, not in how matching itself works.
    std::vector<Trade> matchAtOrBetter(Order& order) {
        std::vector<Trade> trades;
        if (order.side == Side::Buy) {
            matchAgainst(asks_, order, trades, [&](Price restingPrice) {
                return order.price >= restingPrice;
            });
        } else {
            matchAgainst(bids_, order, trades, [&](Price restingPrice) {
                return order.price <= restingPrice;
            });
        }
        return trades;
    }

    // Read-only: would `order` fill completely if we matched it right now?
    // Sums each crossable level's quantity, excluding quantity belonging to
    // the same client -- self-trade prevention means that quantity would be
    // cancelled rather than matched, so it doesn't count as real liquidity.
    template <typename LevelsMap, typename CrossPredicate>
    bool canFullyFill(const LevelsMap& levels, const Order& order, CrossPredicate crosses) {
        Quantity available = 0;
        for (const auto& [price, level] : levels) {
            if (!crosses(price)) break;
            available += level.quantityAvailableTo(order.clientId);
            if (available >= order.quantity) return true;
        }
        return false;
    }

    // A template, not the branch-per-side used in addOrder/cancelOrder --
    // bids_ and asks_ are still two distinct types, but a template lets the
    // compiler generate one function body per type instead of us writing the
    // matching loop out twice by hand. `crosses` tells us whether the best
    // remaining level is still good enough to trade against.
    template <typename LevelsMap, typename CrossPredicate>
    void matchAgainst(LevelsMap& levels, Order& order, std::vector<Trade>& trades,
                       CrossPredicate crosses) {
        while (order.quantity > 0 && !levels.empty()) {
            auto levelIt = levels.begin();
            PriceLevel& level = levelIt->second;
            if (!crosses(level.price())) {
                break; // best remaining price is no longer good enough
            }

            while (order.quantity > 0 && !level.empty()) {
                const Order& resting = level.front();

                if (resting.clientId == order.clientId) {
                    // Self-trade prevention: never match against a resting
                    // order from the same client. We cancel the resting
                    // order and keep going (a real "Cancel Resting" STP
                    // mode) instead of letting it trade against itself.
                    // Real venues offer several STP modes; we implement one.
                    locations_.erase(resting.id);
                    level.popFront();
                    continue;
                }

                Quantity filled = std::min(order.quantity, resting.quantity);
                OrderId restingId = resting.id;
                Price tradePrice = level.price();
                bool restingFullyFilled = (filled == resting.quantity);

                if (order.side == Side::Buy) {
                    trades.push_back(Trade{order.id, restingId, tradePrice, filled});
                } else {
                    trades.push_back(Trade{restingId, order.id, tradePrice, filled});
                }

                order.quantity -= filled;
                level.fillFront(filled);
                if (restingFullyFilled) {
                    locations_.erase(restingId);
                }
            }

            if (level.empty()) {
                levels.erase(levelIt);
            }
        }
    }

    std::map<Price, PriceLevel, std::greater<Price>> bids_;
    std::map<Price, PriceLevel> asks_;
    std::unordered_map<OrderId, OrderLocation> locations_;
};

} // namespace fastbook
