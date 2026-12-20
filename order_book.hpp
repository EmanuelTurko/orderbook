#pragma once

#include "order.hpp"
#include "common.hpp"

#include <atomic>
#include <unordered_map>
#include <random>
#include <boost/functional/hash.hpp>
#include <cassert>
#include <optional>
#include <vector>

using Iterator = std::unordered_map<Id,Order>::iterator;
class OrderBook {
public:
    OrderBook() = default;
    explicit OrderBook(Order &incoming) {
        add(incoming);
    }

    auto add(Order& incoming) -> Id;
    auto remove(Id id) -> bool;
    auto get() const -> const std::unordered_map< Id,Order>&;
    auto trades() const -> const std::vector<Trade>&;
private:
    auto match(Order &incoming) -> void;
    template<OrderType T>
    auto isBetterPrice(Price resting,Price incoming) -> bool;
    template<OrderType T>
    auto canTrade(Price resting,Price incoming) -> bool;
    template<OrderType T>
    auto findBestMatch(const Order& incoming) -> Iterator;
    template<OrderType T>
    auto executeTrade(Order &incoming, Iterator it) -> Quantity;
    template<OrderType T>
    auto match(Order &incoming) -> void;
    template<OrderType T>
    auto recordTrade(const Order&,const Order&,Quantity qty,Price price) -> void;

    std::unordered_map<Id, Order> _orderBook{};
    std::vector<Trade> _trades{};
    std::atomic<int> _id{};

};
