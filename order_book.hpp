#pragma once

#include "order.hpp"

#include <unordered_map>
#include <chrono>
#include <random>
#include <boost/functional/hash.hpp>

enum Side:uint8_t { BUY, SELL,EMPTY };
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

    explicit OrderBook(const Side side,const Order &order) {
        add(side,order);
    }
    auto add(const Side side,const Order& order) -> void {
        _orderBook.emplace(TransactionId(side),order);
    }
    auto get() const -> std::unordered_map<TransactionId, Order, TransactionIdHasher> {
        return _orderBook;
    }

private:
    std::unordered_map<TransactionId, Order, TransactionIdHasher> _orderBook;
};
