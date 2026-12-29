#include "order.hpp"


Order::Order(const ClientId owner, const Side side, const Quantity quantity, const Price price, const TimeInForce tif)
    : _owner(owner)
      , _side(side)
      , _quantity(quantity)
      , _price(price) {
    _id = -1; // -1 = no id yet; OrderBook::add stamps the real one.
    _timestamp = steady_clock::now();
    _tif = tif;
}

[[nodiscard]] auto Order::getSide() const -> Side {
    return _side;
}

[[nodiscard]] auto Order::getSideString() const -> std::string {
    return _side == Side::BUY ? "BUY" : _side == Side::SELL ? "SELL" : "";
}

[[nodiscard]] auto Order::getId() const -> Id {
    return _id;
}

auto Order::getOwner() const -> ClientId {
    return _owner;
}

[[nodiscard]] auto Order::getQuantity() const -> Quantity {
    return _quantity;
}

[[nodiscard]] auto Order::getPrice() const -> Price {
    return _price;
}

[[nodiscard]] auto Order::getTimestamp() const -> steady_clock::time_point {
    return _timestamp;
}

auto Order::getTimeInForce() const -> TimeInForce {
    return _tif;
}

auto Order::setId(Id id) -> void {
    _id = id;
}
auto Order::setQuantity(Quantity qty) -> void {
    _quantity = qty;
}

// Fills part of the order, caller guarantees amount <= remaining. Returns what's left.
auto Order::reduceQuantity(const Quantity amount) -> Quantity {
    assert(amount <= _quantity);

    _quantity -= amount;
    return _quantity;
}
