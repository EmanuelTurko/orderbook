#pragma once

#include <cstdint>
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


private:
    int _quantity{};
    int _price{};

};
