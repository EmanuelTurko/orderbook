#pragma once
#include <chrono>
#include <atomic>
#include <format>
#include <string>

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

    [[nodiscard]] auto getLocalTime() const -> std::string{
        return std::format("{:%H:%M:%S}",
        std::chrono::zoned_time{std::chrono::current_zone(),
            std::chrono::floor<std::chrono::seconds>(time)});
    }
};
using History = Trade;