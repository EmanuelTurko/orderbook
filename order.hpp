#pragma once

#include <cstdint>
#include <string>

inline int gId = 1;

class Order {
public:
    enum Side:std::uint8_t { buy,sell,empty};
    Order() {
        idMaker();
    }

    Order(const Side side,const int quantity, const int price) : _side(side),_quantity(quantity), _price(price) {
        idMaker();
    }
    ~Order(){ gId--;}

    [[nodiscard]] auto getId() const -> int {
        return _id;
    }
    [[nodiscard]] auto getSide() const -> Side {
        return _side;
    }
    [[nodiscard]] auto getQuantity() const -> int {
        return _quantity;
    }
    [[nodiscard]] auto getPrice() const -> int {
        return _price;
    }
    [[nodiscard]] auto sidePrinter() const -> std::string {
        return _side == buy? "buy" : "sell";
    }

private:

    auto sideIndex(int idx) -> Side {
        switch (idx) {
            case 0:
                return buy;
            case 1:
                return sell;
            default:
                return empty;
        }


    }
    auto idMaker() -> void {
        _id = gId++;
    }

    int _id{};
    Side _side{};
    int _quantity{};
    int _price{};

};
