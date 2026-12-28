#include "order.hpp"


Order::Order(const ClientId owner, const OrderType type, const Quantity quantity, const Price price)
    : _owner(owner)
      , _type(type)
      , _quantity(quantity)
      , _price(price) {
    _id = -1; // -1 = no id yet; OrderBook::add stamps the real one.
    _timestamp = steady_clock::now();
}

[[nodiscard]] auto Order::getType() const -> OrderType {
    return _type;
}

[[nodiscard]] auto Order::getTypeString() const -> std::string {
    return _type == BUY ? "BUY" : _type == SELL ? "SELL" : "";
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
