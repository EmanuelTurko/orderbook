#pragma once

#include "common.hpp"
#include <cassert>

enum class Side:uint8_t{BUY,SELL};
enum class TimeInForce:uint8_t{GTC,IOC};

class Order {
public:
    Order() = delete;

    Order(const ClientId owner,const Side side, const Quantity quantity, const Price price, TimeInForce tin = TimeInForce::GTC);

    [[nodiscard]] auto getSide() const -> Side;
    [[nodiscard]] auto getSideString() const -> std::string;
    [[nodiscard]] auto getId() const -> Id;
    [[nodiscard]] auto getOwner() const -> ClientId;
    [[nodiscard]] auto getQuantity() const -> Quantity;
    [[nodiscard]] auto getPrice() const -> Price;
    [[nodiscard]] auto getTimestamp() const -> steady_clock::time_point;
    [[nodiscard]] auto getTimeInForce() const -> TimeInForce;

    auto setId(Id id) -> void;

    auto setQuantity(Quantity qty) -> void;

    auto reduceQuantity(Quantity amount) -> Quantity;

private:
    Id _id{};
    ClientId _owner{};
    Side _side{};
    Quantity _quantity{};
    Price _price{};
    steady_clock::time_point _timestamp{};
    TimeInForce _tin{};


};
