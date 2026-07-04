#pragma once

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "fastbook/types.hpp"

namespace fastbook {

// Binance's CSV writes prices/quantities as fixed-decimal strings, e.g.
// "42283.58" or "0.00069000". Stripping the '.' and parsing the rest as an
// integer gives us the exact scaled integer with zero floating-point
// rounding -- "42283.58" -> 4228358 (price in integer cents).
inline int64_t parseFixedPointToInt(const std::string& field) {
    std::string digits;
    digits.reserve(field.size());
    for (char c : field) {
        if (c != '.') {
            digits.push_back(c);
        }
    }
    return std::stoll(digits);
}

struct HistoricalTrade {
    Price price;        // integer cents
    Quantity quantity;  // integer units of 1e-8 BTC (satoshis)
    bool buyerWasMaker;
};

inline std::vector<HistoricalTrade> loadTrades(const std::string& path) {
    std::ifstream file(path);
    std::vector<HistoricalTrade> trades;
    std::string line;
    while (std::getline(file, line)) {
        std::stringstream row(line);
        std::string tradeId, price, qty, quoteQty, timeMs, isBuyerMaker, isBestMatch;
        std::getline(row, tradeId, ',');
        std::getline(row, price, ',');
        std::getline(row, qty, ',');
        std::getline(row, quoteQty, ',');
        std::getline(row, timeMs, ',');
        std::getline(row, isBuyerMaker, ',');
        std::getline(row, isBestMatch, ',');

        trades.push_back(HistoricalTrade{
            parseFixedPointToInt(price),
            parseFixedPointToInt(qty),
            isBuyerMaker == "True",
        });
    }
    return trades;
}

} // namespace fastbook
