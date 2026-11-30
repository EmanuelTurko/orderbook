#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <chrono>

enum Side:uint8_t { BUY, SELL };
using std::chrono::steady_clock;
class Order {
public:
    Order() = delete;

    Order(const Side side, const int quantity, const int price) : _side(side),_quantity(quantity), _price(price) {
        _timestamp = steady_clock::now();
    }

    auto operator==(const Order& other) const -> bool {
        return  _quantity == other._quantity && _price == other._price;
    }
    [[nodiscard]] auto getSide() const -> Side {
        return _side;
    }
    [[nodiscard]] auto getSideString() const -> std::string {
        return _side == BUY? "BUY" : _side == SELL? "SELL" : "";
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
    Side _side{};
    int _quantity{};
    int _price{};
    steady_clock::time_point _timestamp{};


};
