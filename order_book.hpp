#pragma once

#include "order.hpp"

#include <unordered_map>
#include <chrono>
#include <random>
#include <boost/functional/hash.hpp>
#include <cassert>
#include <iostream>

enum Side:uint8_t { BUY, SELL };
using std::chrono::steady_clock;
struct TransactionId {

    explicit TransactionId(const Side side) {
        _id = makeUniqueId();
        _timestamp = steady_clock::now();
        _side = side;
    }
    auto operator==(const TransactionId &other) const -> bool {
        return _id == other._id && _timestamp == other._timestamp && _side == other._side;
    }
    static auto makeUniqueId() -> int {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution dist(100000,999999);

        return dist(gen);
    }
    [[nodiscard]] auto getSide() const -> Side {
        return _side;
    }
    [[nodiscard]] auto getSideString() const -> std::string {
        return _side == BUY? "BUY" : _side == SELL? "SELL" : "";
    }
    [[nodiscard]] auto getTimestamp() const -> steady_clock::time_point {
        return _timestamp;
    }
    [[nodiscard]] auto getId() const -> int {
        return _id;
    }
private:
    int _id{};
    steady_clock::time_point _timestamp{};
    Side _side;
};
struct TransactionIdHasher {
    auto operator()(const TransactionId &t) const -> std::size_t {
        using boost::hash_value;
        using boost::hash_combine;

        std::size_t seed = 0;

        hash_combine(seed, hash_value(t.getId()));
        hash_combine(seed, hash_value(t.getTimestamp().time_since_epoch().count()));

        return seed;
    }
};



class OrderBook {
public:
    OrderBook() = default;

    explicit OrderBook(const Side side,Order &order) {
        add(side,order);
    }


    auto add(const Side side,Order& order) -> void {
        _currentOrder = &order;
        if (!makeTransaction(side)) {
            _orderBook.emplace(TransactionId(side),order);
        }

    }
    auto get() const -> std::unordered_map<TransactionId, Order, TransactionIdHasher> {
        return _orderBook;
    }

private:
    auto makeTransaction(const Side side) -> bool {
        return side == BUY? buyTransaction() : sellTransaction();
    }
    auto buyTransaction() -> bool {
        std::pair<const TransactionId, Order> *ptr = nullptr;
        for (auto& entry : _orderBook) {
           if (const auto price = entry.second.getPrice(); price <= _currentOrder->getPrice()) {
               if (!ptr) ptr = &entry; // first iteration ptr does not exist
               else if (price == ptr->second.getPrice())
                   ptr = entry.first.getTimestamp() < ptr->first.getTimestamp()? &entry : ptr;
               else if (price < ptr->second.getPrice())
                   ptr = &entry;
           }
        }
        if (!ptr) return false;

        auto quantity = std::min(ptr->second.getQuantity(),_currentOrder->getQuantity());
        if (ptr->second.reduceQuantity(quantity) == 0) {
            _orderBook.erase(ptr->first);
        }
        std::cout << ptr->second.getQuantity() << "\n";
        if (_currentOrder->reduceQuantity(quantity) == 0)
            _currentOrder = nullptr;
        else return buyTransaction();
        return true;
    }
    auto sellTransaction() -> bool {
        return false;
    }
    std::unordered_map<TransactionId, Order, TransactionIdHasher> _orderBook;
    Order* _currentOrder{};
};
