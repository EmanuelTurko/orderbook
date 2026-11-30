#pragma once

#include "order.hpp"

#include <unordered_map>
#include <random>
#include <boost/functional/hash.hpp>
#include <cassert>
#include <iostream>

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
struct TransactionId {

    explicit TransactionId(const Side side) {
        _id = makeUniqueId();
    }
    auto operator==(const TransactionId &other) const -> bool {
        return _id == other._id && _side == other._side;
    }

private:
    int _id{};
};



class OrderBook {
public:
    OrderBook() = default;

    explicit OrderBook(const Side side,Order &order) {
        add(side,order);
    }

    auto add(const Side side,Order& order) -> void {
        _currentOrder = &order;
        if (side == BUY) {
            if (!makeTransaction<BUY>())
            _orderBook.emplace(TransactionId(side),order);
        }
        else {
            if (!makeTransaction<SELL>())
                _orderBook.emplace(TransactionId(side),order);
        }
    }
    auto remove(const int id) -> void {
        erase_if(_orderBook,_orderBook.find(TransactionId().id));
    }
    auto get() const -> std::unordered_map<Id, Order> {
        return _orderBook;
    }
    [[nodiscard]] auto getId() const -> int {
        return _id;
    }
    auto operator==(const int& other) -> bool {
        return _id == other._id
    }
private:
    template<Side T>
    auto isBetter(Price p) -> bool;
    template<Side T>
    auto isBetter(Price p1,Price p2) -> bool;
    template<Side T>
    auto makeTransaction() -> bool {
        std::pair<const TransactionId, Order> *ptr = nullptr;

        for (auto &entry: _orderBook) {
            if (entry.first.getSide() == T) continue;

            if (const auto price =  entry.second.getPrice();isBetter<T>(price)) {
                if (!ptr) ptr = &entry; // first iteration ptr does not exist
                else if (price == ptr->second.getPrice())
                    ptr = entry.first.getTimestamp() < ptr->first.getTimestamp() ? &entry : ptr;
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
