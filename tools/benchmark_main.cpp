#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

#include "fastbook/order_book.hpp"
#include "trade_tape.hpp"

using namespace fastbook;
using Clock = std::chrono::steady_clock;

namespace {

struct TrialResult {
    double p50Micros;
    double p99Micros;
    double p999Micros;
    double maxMicros;
    double throughputOpsPerSec;
};

// sortedMicros must already be sorted ascending. This is a simple
// nearest-rank percentile, not interpolated -- good enough at the sample
// sizes we're using (20,000+ latencies per trial).
double percentile(const std::vector<double>& sortedMicros, double fraction) {
    std::size_t index = static_cast<std::size_t>(fraction * (sortedMicros.size() - 1));
    return sortedMicros[index];
}

double mean(const std::vector<double>& values) {
    return std::accumulate(values.begin(), values.end(), 0.0) / static_cast<double>(values.size());
}

double stddev(const std::vector<double>& values) {
    double m = mean(values);
    double sumSquaredDiffs = 0.0;
    for (double v : values) {
        sumSquaredDiffs += (v - m) * (v - m);
    }
    return std::sqrt(sumSquaredDiffs / static_cast<double>(values.size()));
}

// Runs the full trade tape through a FRESH order book once, timing every
// single submitOrder call individually. Note this measurement itself has a
// real cost: calling the clock 20,000+ times inside the loop adds its own
// small overhead, which is baked into every number below. A production
// benchmark harness would use a lower-overhead timer (e.g. rdtsc) or batch
// timing instead -- this is a Phase-5-adjacent "naive vs real" gap we are
// flagging, not hiding.
TrialResult runOneTrial(const std::vector<HistoricalTrade>& trades) {
    OrderBook book;
    constexpr ClientId marketMakerClient = 1;
    constexpr ClientId realFlowClient = 2;
    const Price seedPrice = trades.front().price;
    constexpr Quantity seedDepth = 100'000'000;

    for (int i = 1; i <= 20; ++i) {
        book.addOrder(Order{static_cast<OrderId>(1000 + i), Side::Buy, OrderType::Limit,
                             seedPrice - i, seedDepth, marketMakerClient});
        book.addOrder(Order{static_cast<OrderId>(2000 + i), Side::Sell, OrderType::Limit,
                             seedPrice + i, seedDepth, marketMakerClient});
    }

    std::vector<double> latenciesMicros;
    latenciesMicros.reserve(trades.size());

    OrderId nextOrderId = 3000;
    auto wallStart = Clock::now();
    for (const auto& historical : trades) {
        Side incomingSide = historical.buyerWasMaker ? Side::Sell : Side::Buy;
        Order incoming{nextOrderId++, incomingSide, OrderType::IOC, historical.price,
                        historical.quantity, realFlowClient};

        auto opStart = Clock::now();
        book.submitOrder(incoming);
        auto opEnd = Clock::now();
        latenciesMicros.push_back(std::chrono::duration<double, std::micro>(opEnd - opStart).count());
    }
    auto wallEnd = Clock::now();

    std::sort(latenciesMicros.begin(), latenciesMicros.end());
    double wallSeconds = std::chrono::duration<double>(wallEnd - wallStart).count();

    return TrialResult{
        percentile(latenciesMicros, 0.50),
        percentile(latenciesMicros, 0.99),
        percentile(latenciesMicros, 0.999),
        latenciesMicros.back(),
        static_cast<double>(trades.size()) / wallSeconds,
    };
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: fastbook_benchmark <path-to-trades.csv> [num_trials]\n";
        return 1;
    }
    int numTrials = (argc >= 3) ? std::stoi(argv[2]) : 15;

    auto trades = loadTrades(argv[1]);
    if (trades.empty()) {
        return 1;
    }
    std::cout << "Loaded " << trades.size() << " orders, running " << numTrials
              << " independent trials\n\n";

    std::vector<TrialResult> results;
    for (int trial = 0; trial < numTrials; ++trial) {
        results.push_back(runOneTrial(trades));
    }

    std::cout << std::fixed << std::setprecision(3);
    std::cout << std::left << std::setw(7) << "trial" << std::setw(10) << "p50(us)"
              << std::setw(10) << "p99(us)" << std::setw(11) << "p99.9(us)" << std::setw(10)
              << "max(us)" << "throughput(ops/sec)\n";
    for (int i = 0; i < numTrials; ++i) {
        const TrialResult& r = results[i];
        std::cout << std::left << std::setw(7) << i << std::setw(10) << r.p50Micros
                  << std::setw(10) << r.p99Micros << std::setw(11) << r.p999Micros
                  << std::setw(10) << r.maxMicros << std::setprecision(0) << r.throughputOpsPerSec
                  << std::setprecision(3) << "\n";
    }

    std::vector<double> p50s, p99s, p999s, throughputs;
    for (const auto& r : results) {
        p50s.push_back(r.p50Micros);
        p99s.push_back(r.p99Micros);
        p999s.push_back(r.p999Micros);
        throughputs.push_back(r.throughputOpsPerSec);
    }

    // The point of this section: don't trust any single trial above. Report
    // how much these numbers actually move around run to run.
    std::cout << "\n--- stability across " << numTrials << " trials ---\n";
    std::cout << "p50   mean=" << mean(p50s) << "us  stddev=" << stddev(p50s) << "us\n";
    std::cout << "p99   mean=" << mean(p99s) << "us  stddev=" << stddev(p99s) << "us\n";
    std::cout << "p99.9 mean=" << mean(p999s) << "us  stddev=" << stddev(p999s) << "us\n";
    std::cout << std::setprecision(0);
    std::cout << "throughput mean=" << mean(throughputs) << " ops/sec  stddev="
              << stddev(throughputs) << " ops/sec\n";

    return 0;
}
