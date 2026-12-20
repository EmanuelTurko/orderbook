#include "order_book.hpp"

#include <functional>

template<>
auto OrderBook::isBetterPrice<BUY>(Price resting,Price incoming) -> bool {
    return resting <= incoming;
}
template<>
auto OrderBook::isBetterPrice<SELL>(Price resting,Price incoming) -> bool {
    return incoming <= resting;
}
template<>
auto OrderBook::canTrade<BUY>(Price resting,Price incoming) -> bool {
    return resting < incoming;
}
template<>
auto OrderBook::canTrade<SELL>(Price resting,Price incoming) -> bool {
    return incoming < resting;
}
template<OrderType T>
auto OrderBook::findBestMatch(const Order& incoming) -> Iterator {

    auto best = _orderBook.end();

    for (auto it = _orderBook.begin(); it != _orderBook.end(); ++it) {
        auto& [id,order] = *it;
        if (order.getType() == T) continue;

        if (Price price = order.getPrice(); canTrade<T>(price, incoming.getPrice())) {
            if (best == _orderBook.end() || isBetterPrice<T>(price,best->second.getPrice())) best = it;
            else if (price == best->second.getPrice())
                best = order.getTimestamp() < best->second.getTimestamp()? it : best;
        }
    }
    return best;
}
template<OrderType T>
auto OrderBook::executeTrade(Order& incoming, std::unordered_map<Id,Order>::iterator it) -> Quantity {
    assert(it != _orderBook.end());

    auto quantity = std::min(incoming.getQuantity(),it->second.getQuantity());

    _trades.emplace_back(Trade{.time = steady_clock::now(), .buyId = , .sellId = , .qty = quantity, .price = })
    if (it->second.reduceQuantity(quantity) == 0)
        _orderBook.erase(it);

    incoming.reduceQuantity(quantity);
    return quantity;
}

template<OrderType T>
auto OrderBook::match(Order& incoming) -> void {

    while (incoming.getQuantity() > 0) {
        auto it = findBestMatch<T>(incoming);
        if (it == _orderBook.end()) break;

        executeTrade<T>(incoming,it);
    }
}
auto OrderBook::match(Order& incoming) -> void {
    incoming.getType() == BUY? match<BUY>(incoming) : match<SELL>(incoming);
}

auto OrderBook::trades() const -> const std::vector<Trade>& {
    return _trades;
}

auto OrderBook::add(Order& incoming) -> std::optional<Id> {
    std::optional<Id> id{};

    match(incoming);
    if (incoming.getQuantity() != 0) {
        id = _id.fetch_add(1);
        _orderBook.emplace(*id,incoming);
        return id;
    }
    return -1; // temporary dummy number

}
auto OrderBook::remove(const Id id) -> bool {
    if (_orderBook.contains(id))
        return _orderBook.erase(id) > 0;
    return false;
}
auto OrderBook::get() const -> const std::unordered_map<Id, Order>& {
    return _orderBook;
}