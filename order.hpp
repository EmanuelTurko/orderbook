#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <chrono>

enum OrderType:uint8_t { BUY, SELL };
using std::chrono::steady_clock;
class Order {
public:
    Order() = delete;

    Order(const OrderType type, const int quantity, const int price) : _type(type),_quantity(quantity), _price(price) {
        _timestamp = steady_clock::now();
    }

    auto operator==(const Order& other) const -> bool {
        return  _quantity == other._quantity && _price == other._price;
    }
    [[nodiscard]] auto getType() const -> OrderType {
        return _type;
    }
    [[nodiscard]] auto getSideString() const -> std::string {
        return _type == BUY? "BUY" : _type == SELL? "SELL" : "";
    }
    [[nodiscard]] auto getQuantity() const -> int {
        return _quantity;
    }
    [[nodiscard]] auto getPrice() const -> int {
        return _price;
    }
    [[nodiscard]] auto getTimestamp() const -> steady_clock::time_point {
        return _timestamp;
    }

    auto reduceQuantity(const int amount) -> int {
        if (amount < _quantity) {
            const auto left= _quantity - amount;
            _quantity = left;
            return left;
        }
        else if (amount == _quantity) {
            _quantity = 0;
            return 0;
        }
        const auto left = amount - _quantity;
        _quantity = 0;
        return left;
    }


private:
    OrderType _type{};
    int _quantity{};
    int _price{};
    steady_clock::time_point _timestamp{};


};
