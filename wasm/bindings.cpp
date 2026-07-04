// Exposes fastbook::OrderBook to JavaScript via Emscripten's embind. This
// file only wraps and reshapes data for the browser -- all the actual order
// book/matching logic is the exact same C++ from include/fastbook, compiled
// to WebAssembly rather than a native binary. Nothing here is a
// reimplementation.
#include <emscripten/bind.h>

#include "fastbook/order_book.hpp"

using namespace emscripten;
using namespace fastbook;

namespace {

struct JsLevel {
    double price;
    double quantity;
};

struct JsSubmitResult {
    int tradeCount;
    double totalFilled;
};

class WasmOrderBook {
public:
    JsSubmitResult submit(int side, int type, double price, double quantity, double clientId,
                          double orderId) {
        Order order{
            static_cast<OrderId>(orderId),
            side == 0 ? Side::Buy : Side::Sell,
            static_cast<OrderType>(type),
            static_cast<Price>(price),
            static_cast<Quantity>(quantity),
            static_cast<ClientId>(clientId),
        };
        auto trades = book_.submitOrder(order);
        double filled = 0;
        for (const auto& trade : trades) {
            filled += static_cast<double>(trade.quantity);
        }
        return JsSubmitResult{static_cast<int>(trades.size()), filled};
    }

    bool cancel(double orderId) {
        return book_.cancelOrder(static_cast<OrderId>(orderId));
    }

    std::vector<JsLevel> topBids(int count) const {
        return toJsLevels(book_.topBids(count));
    }

    std::vector<JsLevel> topAsks(int count) const {
        return toJsLevels(book_.topAsks(count));
    }

private:
    static std::vector<JsLevel> toJsLevels(const std::vector<std::pair<Price, Quantity>>& levels) {
        std::vector<JsLevel> result;
        result.reserve(levels.size());
        for (const auto& [price, quantity] : levels) {
            result.push_back(JsLevel{static_cast<double>(price), static_cast<double>(quantity)});
        }
        return result;
    }

    OrderBook book_;
};

} // namespace

EMSCRIPTEN_BINDINGS(fastbook_module) {
    value_object<JsLevel>("Level")
        .field("price", &JsLevel::price)
        .field("quantity", &JsLevel::quantity);

    value_object<JsSubmitResult>("SubmitResult")
        .field("tradeCount", &JsSubmitResult::tradeCount)
        .field("totalFilled", &JsSubmitResult::totalFilled);

    register_vector<JsLevel>("LevelVector");

    class_<WasmOrderBook>("OrderBook")
        .constructor<>()
        .function("submit", &WasmOrderBook::submit)
        .function("cancel", &WasmOrderBook::cancel)
        .function("topBids", &WasmOrderBook::topBids)
        .function("topAsks", &WasmOrderBook::topAsks);
}
