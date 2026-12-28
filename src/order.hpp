#pragma once

#include "common.hpp"
#include <cassert>

enum OrderType:uint8_t { BUY, SELL };
class Order {
public:
    Order() = delete;

    Order(const ClientId owner,const OrderType type, const Quantity quantity, const Price price);

    [[nodiscard]] auto getType() const -> OrderType;
    [[nodiscard]] auto getTypeString() const -> std::string;
    [[nodiscard]] auto getId() const -> Id;
    [[nodiscard]] auto getOwner() const -> ClientId;
    [[nodiscard]] auto getQuantity() const -> Quantity;
    [[nodiscard]] auto getPrice() const -> Price;
    [[nodiscard]] auto getTimestamp() const -> steady_clock::time_point;

    auto setId(Id id) -> void;

    auto setQuantity(Quantity qty) -> void;

    auto reduceQuantity(Quantity amount) -> Quantity;

private:
    Id _id{};
    ClientId _owner{};
    OrderType _type{};
    Quantity _quantity{};
    Price _price{};
    steady_clock::time_point _timestamp{};


};
