#pragma once

#include <atomic>

#include "order.hpp"

#include <unordered_map>
#include <random>
#include <boost/functional/hash.hpp>
#include <cassert>
#include <iostream>
#include <optional>

using Price = int;
using Id = int;

class OrderBook {
public:
    OrderBook() = default;
    explicit OrderBook(Order &order) {
        add(order);
    }

    auto add(Order& order) -> std::optional<Id>;
    auto remove(Id id) -> bool;
    auto get() const -> std::unordered_map<Id,Order>;
private:
    template<Side T>
    auto isBetterEq(Price p1,Price p2) -> bool;
    template<Side T>
    auto isBetter(Price p1,Price p2) -> bool;
    template<Side T>
    auto tryMakeTransactionPartial(Order& order) -> bool;
    auto tryMakeTransactionFully(Order& order) -> bool;
    std::unordered_map<Id, Order> _orderBook{};
    std::atomic<int> _id{};
};
