#include "order_book.hpp"

#include <functional>

template<>
auto OrderBook::isBetterEq<BUY>(Price p1,Price p2) -> bool {
    return p1 <= p2;
}
template<>
auto OrderBook::isBetterEq<SELL>(Price p1,Price p2) -> bool {
    return p1 <= p2;
}
template<>
auto OrderBook::isBetter<BUY>(Price p1,Price p2) -> bool {
    return p1 < p2;
}
template<>
auto OrderBook::isBetter<SELL>(Price p1,Price p2) -> bool {
    return p1 < p2;
}
template<OrderType T>
auto OrderBook::tryMakeTransactionPartial(Order& order) -> bool {
    std::pair<const Id, Order> *ptr{};

    for (auto &entry: _orderBook) {
        if (entry.second.getType() == T) continue;

        if (const auto price =  entry.second.getPrice();isBetterEq<T>(price,order.getPrice())) {
            if (!ptr) ptr = &entry; // first iteration ptr points to nullptr
            else if (price == ptr->second.getPrice())
                ptr = entry.second.getTimestamp() < ptr->second.getTimestamp() ? &entry : ptr;
            else if (isBetter<T>(price,ptr->second.getPrice()))
                ptr = &entry;
        }
    }
    if (!ptr) return false;

    const auto quantity = std::min(ptr->second.getQuantity(),order.getQuantity());
    if (ptr->second.reduceQuantity(quantity) == 0)
        _orderBook.erase(ptr->first);

    if (order.reduceQuantity(quantity) != 0)
        return  tryMakeTransactionPartial<T>(order);

    return true;
}
auto OrderBook::tryMakeTransactionFully(Order& order) -> bool {
    return order.getType() == BUY? tryMakeTransactionPartial<BUY>(order) : tryMakeTransactionPartial<SELL>(order);
}

auto OrderBook::add(Order& order) -> std::optional<Id> {
    std::optional<Id> id{};
    if (!tryMakeTransactionFully(order)) {
        id = _id.fetch_add(1);
        _orderBook.emplace(*id,order);
    }
    return id;
}
auto OrderBook::remove(const Id id) -> bool {
    if (_orderBook.contains(id))
        return _orderBook.erase(id) > 0;
    return false;
}
auto OrderBook::get() const -> std::unordered_map<Id, Order> {
    return _orderBook;
}