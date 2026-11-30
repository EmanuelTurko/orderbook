#pragma once

#include "order.hpp"

#include <unordered_map>
#include <random>
#include <boost/functional/hash.hpp>
#include <cassert>
#include <iostream>
#include <optional>

using std::chrono::steady_clock;
using Price = int;
using Id = int;
static auto makeUniqueId() -> int {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution dist(100000,999999);

    return dist(gen);
}
struct IdHasher {
    auto operator()(const int &id) const -> std::size_t {
        using boost::hash_value;
        using boost::hash_combine;

        std::size_t seed = 0;

        hash_combine(seed, hash_value(id));

        return seed;
    }
};


class OrderBook {
public:
    OrderBook() = default;
    explicit OrderBook(Order &order) {
        add(order);
    }

    auto add(Order& order) -> std::optional<Id> {
        std::optional<Id> id{};
        _currentOrder = &order;
        if (order.getSide() == BUY) {
            if (!makeTransaction<BUY>())
            _orderBook.emplace(*id = makeUniqueId(),order);
        }
        else {
            if (!makeTransaction<SELL>())
                _orderBook.emplace(*id = makeUniqueId(),order);
        }
        return id.has_value()? id : std::nullopt;
    }
    auto remove(const Id id) -> void {
        if (_orderBook.contains(id))
            _orderBook.erase(id);
    }
    auto get() const -> std::unordered_map<Id, Order> {
        return _orderBook;
    }
private:
    template<Side T>
    auto isBetter(Price p) -> bool;
    template<Side T>
    auto isBetter(Price p1,Price p2) -> bool;
    template<Side T>
    auto makeTransaction() -> bool {
        std::pair<const Id, Order> *ptr{};

        for (auto &entry: _orderBook) {
            if (entry.second.getSide() == T) continue;

            if (const auto price =  entry.second.getPrice();isBetter<T>(price)) {
                if (!ptr) ptr = &entry; // first iteration ptr points to nullptr
                else if (price == ptr->second.getPrice())
                    ptr = entry.second.getTimestamp() < ptr->second.getTimestamp() ? &entry : ptr;
                else if (isBetter<T>(price,ptr->second.getPrice()))
                    ptr = &entry;
            }
        }
        if (!ptr) return false;

        const auto quantity = std::min(ptr->second.getQuantity(),_currentOrder->getQuantity());
        if (ptr->second.reduceQuantity(quantity) == 0) {
            _orderBook.erase(ptr->first);
        }
        if (_currentOrder->reduceQuantity(quantity) == 0)
            _currentOrder = nullptr;
        else return makeTransaction<T>();
        return true;
    }
    std::unordered_map<Id, Order> _orderBook;
    Order* _currentOrder{};
};
