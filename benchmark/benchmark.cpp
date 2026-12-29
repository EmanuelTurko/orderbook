#include <algorithm>
#include <random>
#include <vector>
#include <iostream>


#include "../src/book/order_book.hpp"
#include "../src/book/order.hpp"

using steady_clock = std::chrono::steady_clock;
using nanoseconds = std::chrono::nanoseconds;


struct BenchResult {
    std::size_t orders;
    double seconds;
    std::int64_t p50;   // the three times are in nanoseconds
    std::int64_t p99;
    std::int64_t max;
    std::size_t inBook;
};

auto toMicros(std::int64_t nanos) -> double {
    return nanos / 1000.0;
}

auto printTable(const std::vector<BenchResult>& results) -> void {
    std::cout << "|  orders |    ops/s |  p50 us |  p99 us |  max us | in book |\n"
              << "|---------|----------|---------|---------|---------|---------|\n";
    for (const auto& r : results)
        std::cout << std::format("| {:>7} | {:>8.0f} | {:>7.2f} | {:>7.2f} | {:>7.2f} | {:>7} |\n",
            r.orders, r.orders / r.seconds, toMicros(r.p50), toMicros(r.p99), toMicros(r.max), r.inBook);
}

auto printSummary(const BenchResult& r) -> void {
    std::cout << std::format("\nSummary for {} orders\n", r.orders)
              << std::format("  total time:      {:.2f} s\n", r.seconds)
              << std::format("  typical order:   {:.2f} us\n", toMicros(r.p50))
              << std::format("  slowest 1%:      over {:.2f} us\n", toMicros(r.p99))
              << std::format("  slowest order:   {:.2f} us\n", toMicros(r.max))
              << std::format("  still in book:   {}\n", r.inBook);
}

auto makeOrders(std::size_t count, unsigned seed)-> std::vector<Order> {
    std::mt19937 rng{seed};
    std::uniform_int_distribution<Quantity> quantity(1,1'000'000);
    std::uniform_int_distribution<Price> price(900,1'000);
    std::uniform_int_distribution<ClientId> owner(1,20);
    std::bernoulli_distribution side(0.5);


    std::vector<Order> out{};
    out.reserve(count);
    for (std::size_t i = 0; i<count;++i) {
        Side type = side(rng)? Side::BUY : Side::SELL;
        out.emplace_back(owner(rng),type,quantity(rng),price(rng));
    }
    return out;
}
auto percentile(const std::vector<std::int64_t>& sorted,double p) -> std::int64_t {
    return sorted[static_cast<std::size_t>(p*(sorted.size() -1))];
}

auto runBenchmark(std::size_t count) -> BenchResult {
    const auto orders = makeOrders(count,42);

    OrderBook a{};
    const auto start = steady_clock::now();
    for (auto o : orders)
        a.add(o);
    const std::chrono::duration<double> seconds = steady_clock::now() - start;

    OrderBook b{};
    std::vector<std::int64_t> times{};
    times.reserve(count);
    for (auto o : orders) {
        const auto t1 = steady_clock::now();
        b.add(o);
        const auto t2 = steady_clock::now();
        times.emplace_back(std::chrono::duration_cast<nanoseconds>(t2-t1).count());
    }
    std::ranges::sort(times);

    return {count, seconds.count(), percentile(times, 0.50), percentile(times, 0.99),
            times.back(), a.get().size()};
}
auto main(int argc, char* argv[]) -> int {
    std::vector<std::size_t> sizes{10'000, 50'000, 100'000};
    if (argc > 1) sizes = {std::stoul(argv[1])};   // only the size passed

    std::vector<BenchResult> results;
    for (const auto size : sizes)
        results.push_back(runBenchmark(size));

    printTable(results);
    printSummary(results.back());
}