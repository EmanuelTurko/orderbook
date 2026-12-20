#pragma once
#include <chrono>
#include <atomic>

using Id = std::atomic<int>;
using Price = int;
using Quantity = int;
using steady_clock = std::chrono::steady_clock;
struct Trade {
    steady_clock::time_point time;
    Id buyId;
    Id sellId;
    Quantity qty;
    Price price;
};