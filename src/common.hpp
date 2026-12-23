#pragma once
#include <chrono>
#include <atomic>

using Id = int;
using ClientId = int;
using Price = int;
using Quantity = int;
using steady_clock = std::chrono::steady_clock;
using system_clock = std::chrono::system_clock;
enum class ErrorCode{INVALID_COMMAND,NOT_FOUND,NOT_OWNER};
struct Trade {
    system_clock::time_point time;
    ClientId buyer;
    Id buyId;
    ClientId seller;
    Id sellId;
    Quantity qty;
    Price price;
};