#pragma once

#include "order.hpp"

#include <unordered_map>
#include <chrono>

enum Side:uint8_t {BUY,SELL};

using Id = int;
using std::chrono::steady_clock;
class OrderBook {
public:
    OrderBook(){
    }

private:
    struct TransactionId{
        Id id{};
        steady_clock::time_point timestamp{};

        TransactionId() {
            id = makeUniqueId();
            timestamp = steady_clock::now();
        }
    };
    std::unordered_map<TransactionId,Order> _orderBook;
};