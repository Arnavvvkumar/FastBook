#include <chrono>
#include <iostream>

#include "fastbook/order_book.hpp"
#include "trade_tape.hpp"

using namespace fastbook;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: fastbook_replay <path-to-trades.csv>\n";
        return 1;
    }

    auto trades = loadTrades(argv[1]);
    std::cout << "Loaded " << trades.size() << " real historical trades\n";
    if (trades.empty()) {
        return 1;
    }

    OrderBook book;
    constexpr ClientId marketMakerClient = 1;  // our synthetic resting liquidity
    constexpr ClientId realFlowClient = 2;      // the replayed historical trades
    const Price seedPrice = trades.front().price;
    constexpr Quantity seedDepth = 100'000'000;  // 1 BTC per level -- plenty of depth

    // We don't have Binance's actual resting book (that data isn't free or
    // public -- see data/README.md), only the trade tape. So we manufacture
    // plausible liquidity ourselves for the real trades to match against.
    // A real replay setup would use the ACTUAL resting book from a full
    // depth feed instead of approximating it like this.
    for (int i = 1; i <= 20; ++i) {
        book.addOrder(Order{static_cast<OrderId>(1000 + i), Side::Buy, OrderType::Limit,
                             seedPrice - i, seedDepth, marketMakerClient});
        book.addOrder(Order{static_cast<OrderId>(2000 + i), Side::Sell, OrderType::Limit,
                             seedPrice + i, seedDepth, marketMakerClient});
    }

    OrderId nextOrderId = 3000;
    Quantity totalFilled = 0;
    std::size_t totalTradesProduced = 0;

    auto start = std::chrono::steady_clock::now();
    for (const auto& historical : trades) {
        // is_buyer_maker == true means the buy side was already resting, so
        // the incoming (aggressive) side was the seller, and vice versa.
        Side incomingSide = historical.buyerWasMaker ? Side::Sell : Side::Buy;

        Order incoming{nextOrderId++, incomingSide, OrderType::IOC, historical.price,
                        historical.quantity, realFlowClient};
        auto producedTrades = book.submitOrder(incoming);

        totalTradesProduced += producedTrades.size();
        for (const auto& trade : producedTrades) {
            totalFilled += trade.quantity;
        }
    }
    auto end = std::chrono::steady_clock::now();

    double seconds = std::chrono::duration<double>(end - start).count();
    std::cout << "Replayed " << trades.size() << " real orders in " << seconds << "s ("
              << static_cast<double>(trades.size()) / seconds << " orders/sec)\n";
    std::cout << "Produced " << totalTradesProduced << " trades against our seeded liquidity\n";
    std::cout << "Total filled quantity (1e-8 BTC units): " << totalFilled << "\n";

    return 0;
}
