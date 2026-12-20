#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <atomic>


#include "common.hpp"

enum OrderType:uint8_t { BUY, SELL };
class Order {
public:
    Order() = delete;

    Order(const OrderType type, const Quantity quantity, const Price price)
        :_type(type)
        ,_quantity(quantity)
        ,_price(price) {
        _id = -1;
        _timestamp = steady_clock::now();
    }

    auto operator==(const Order& other) const -> bool {
        return  _quantity == other._quantity && _price == other._price;
    }
    auto setId(Id id) -> void { _id = id;}
    [[nodiscard]] auto getType() const -> OrderType {
        return _type;
    }
    [[nodiscard]] auto getTypeString() const -> std::string {
        return _type == BUY? "BUY" : _type == SELL? "SELL" : "";
    }
    [[nodiscard]] auto getId() const -> Id {
        return _id;
    }
    [[nodiscard]] auto getQuantity() const -> Quantity {
        return _quantity;
    }
    [[nodiscard]] auto getPrice() const -> Price {
        return _price;
    }
    [[nodiscard]] auto getTimestamp() const -> steady_clock::time_point {
        return _timestamp;
    }

    auto reduceQuantity(const int amount) -> Quantity {
        Quantity left{};

        if (amount < _quantity) {
            left = _quantity - amount;
            _quantity = left;
        }
        else if (amount == _quantity) {
            _quantity = left = 0;
        }
        else {
            left = amount - _quantity;
            _quantity = 0;
        }
        return left;
    }
    auto print() const -> std::stringstream {
        std::stringstream ss{};
        ss << getTypeString() << " " << _quantity << " " << _price << "\n";
        return ss;
        //std::cout << "type: " << getTypeString() << "price: " << _price << "quantity: " << _quantity << "\n";
    }

private:
    Id _id{};
    OrderType _type{};
    Quantity _quantity{};
    Price _price{};
    steady_clock::time_point _timestamp{};


};
