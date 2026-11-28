#pragma once

#include <cstdint>
#include <iostream>
#include <string>


class Order {
public:
    Order() = delete;

    Order(const int quantity, const int price) : _quantity(quantity), _price(price) {
    }

    auto operator==(const Order& other) const -> bool {
        return  _quantity == other._quantity && _price == other._price;
    }
    [[nodiscard]] auto getQuantity() const -> int {
        return _quantity;
    }
    [[nodiscard]] auto getPrice() const -> int {
        return _price;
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
    int _quantity{};
    int _price{};

};
