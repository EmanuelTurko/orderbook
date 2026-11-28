#pragma once

#include "order.hpp"

#include <unordered_map>
#include <chrono>
#include <random>
#include <boost/functional/hash.hpp>

using std::chrono::steady_clock;

struct TransactionId {
    int id{};
    steady_clock::time_point timestamp{};

    TransactionId() {
        id = makeUniqueId();
        timestamp = steady_clock::now();
    }
    auto operator==(const TransactionId &other) const -> bool {
        return id == other.id && timestamp == other.timestamp;
    }
    static auto makeUniqueId() -> int {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(100000,999999);

        return dist(gen);
    }
};

struct TransactionIdHasher {
    auto operator()(const TransactionId &t) const -> std::size_t {
        using boost::hash_value;
        using boost::hash_combine;

        std::size_t seed = 0;

        hash_combine(seed, hash_value(t.id));
        hash_combine(seed, hash_value(t.timestamp.time_since_epoch().count()));

        return seed;
    }
};

enum Side:uint8_t { BUY, SELL };

class OrderBook {
public:
    OrderBook() = default;

    explicit OrderBook(const Order &order) {
        _orderBook.emplace(TransactionId(), order);
    }

private:
    std::unordered_map<TransactionId, Order, TransactionIdHasher> _orderBook;
};
