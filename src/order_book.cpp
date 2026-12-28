#include "order_book.hpp"

#include <functional>
#include <ranges>
#include <utility>
#include <map>

#include "protocol.hpp"

template<>
auto OrderBook::isBetterPrice<BUY>(Price resting,Price incoming) -> bool {
    return resting < incoming;
}
template<>
auto OrderBook::isBetterPrice<SELL>(Price resting,Price incoming) -> bool {
    return incoming < resting;
}
template<>
auto OrderBook::canTrade<BUY>(Price resting,Price incoming) -> bool {
    return resting <= incoming;
}
template<>
auto OrderBook::canTrade<SELL>(Price resting,Price incoming) -> bool {
    return incoming <= resting;
}


// Incoming is the buyer: append it to the tape with buy/sell ids in the right slots
template<>
auto OrderBook::recordTrade<BUY>(const Order &buyer,const Order &seller,Quantity qty,Price price) -> void {
    _trades.emplace_back(Trade{
        .time = system_clock::now(),
        .buyer = buyer.getOwner(),
        .buyId = buyer.getId(),
        .seller = seller.getOwner(),
        .sellId = seller.getId(),
        .qty = qty,
        .price = price
    });
}
template<>
auto OrderBook::recordTrade<SELL>(const Order &seller,const Order &buyer,Quantity qty,Price price) -> void {
    _trades.emplace_back(Trade{
        .time = system_clock::now(),
        .buyer = buyer.getOwner(),
        .buyId = buyer.getId(),
        .seller = seller.getOwner(),
        .sellId = seller.getId(),
        .qty = qty,
        .price = price
    });
}

template<OrderType T>
auto OrderBook::findBestMatch(const Order& incoming) -> Order* {

    for (auto& [price,queue] : opposite<T>()) {
        if (!canTrade<T>(price,incoming.getPrice()))
            return nullptr;

        for (auto& order : queue) {
            if (order.getOwner() == incoming.getOwner())
                continue;

            return &order;
        }
    }
    return nullptr;
}
template<OrderType T>
auto OrderBook::executeTrade(Order& incoming, Order& resting) -> TradeResult {

    const auto quantity = std::min(incoming.getQuantity(),resting.getQuantity());
    const auto price = resting.getPrice();
    recordTrade<T>(incoming,resting,quantity,price);

    incoming.reduceQuantity(quantity);
    if (resting.reduceQuantity(quantity) == 0)
        eraseResting(resting.getId());

    return{quantity,static_cast<std::int64_t>(quantity)*price};
}
// Keeps trading until the incoming order is filled or nothing crosses anymore
template<OrderType T>
auto OrderBook::match(Order& incoming) -> MatchResult {
    assert(incoming.getType() == T);
    MatchResult mr{};

    while (incoming.getQuantity() > 0) {
        auto* order = findBestMatch<T>(incoming);
        if (!order) break;

        auto result = executeTrade<T>(incoming,*order);
        mr.tr.filled += result.filled;
        mr.tr.notional += result.notional;
    }
    mr.remaining = incoming.getQuantity();
    return mr;
}

template<OrderType T>
auto OrderBook::opposite() -> auto & {
    if constexpr (T == BUY) return _asks;
    else return _bids;
}

// Runtime side -> compile-time side dispatch
auto OrderBook::match(Order& incoming) -> MatchResult {
    return incoming.getType() == BUY? match<BUY>(incoming) : match<SELL>(incoming);
}

auto OrderBook::insertResting(const Order &order) -> void {
    const auto price = order.getPrice();
    const auto type = order.getType();

    auto& queue = type == BUY? _bids[price] : _asks[price];
    const auto iterator = queue.insert(queue.end(),order);
    _index[order.getId()] = Locator{type,price,iterator};

}

auto OrderBook::eraseResting(const Id id) -> void {
    const auto it = _index.find(id);
    if (it == _index.end()) return;

    auto&[type, price, iterator] = it->second;
    auto& queue = type == BUY? _bids[price] : _asks[price];
    queue.erase(iterator);

    if (queue.empty()) {
        if (type == BUY)
            _bids.erase(price);
        else _asks.erase(price);
    }
    _index.erase(it);
}

auto OrderBook::trades() const -> std::vector<Trade> {
    std::scoped_lock lock(_mtx);
    return _trades;
}

auto OrderBook::getHistoryOf(ClientId owner) const -> std::vector<History> {

    std::vector<Trade> trades;
    std::scoped_lock lock(_mtx);
    for (const auto& trade : _trades | std::views::filter([&](const auto &t) {
        return t.seller == owner || t.buyer == owner;
    }))
        trades.emplace_back(trade);
    return trades;
}

auto OrderBook::find(const Id id) -> std::optional<Order> {
    std::scoped_lock lock(_mtx);

    if (const auto it = _index.find(id); it != _index.end())
        return *it->second.iterator;
    return std::nullopt;
}

auto OrderBook::depth() const -> Depth {
    std::scoped_lock lock(_mtx);
    Depth d;

    for (const auto& [price,queue] : _bids) {
        Level l{price,0,0};
        for (const auto& order : queue) {
            l.qty += order.getQuantity();
            l.orders++;
        }
        d.bids.emplace_back(l);
    }
    for (const auto& [price,queue] : _asks | std::views::reverse) {
        Level l{price,0,0};
        for (const auto& order : queue) {
            l.qty += order.getQuantity();
            l.orders++;
        }
        d.asks.emplace_back(l);
    }
    return d;
}

auto OrderBook::add(Order &incoming) -> AddResult {
    std::scoped_lock lock(_mtx);
    const auto id = _id.fetch_add(1);
    incoming.setId(id);

    const auto result = match(incoming);
    if (incoming.getQuantity() != 0)
        insertResting(incoming);

    return {id,result};
}
auto OrderBook::cancel(const ClientId owner,const Id id) -> CancelResult {
    std::scoped_lock lock(_mtx);
    const auto it = _index.find(id);

    if (it == _index.end())
        return {RemoveResult::NotFound,std::nullopt};
    if (owner != it->second.iterator->getOwner())
        return {RemoveResult::NotOwner,std::nullopt};

    auto qty = it->second.iterator->getQuantity();
    eraseResting(id);
    return {RemoveResult::Removed,qty};
}
auto OrderBook::get() const -> std::unordered_map<Id, Order> {
    std::scoped_lock lock(_mtx);
    return _orderBook;
}

auto OrderBook::getOrdersOf(const ClientId owner) const -> std::vector<Order> {
    std::scoped_lock lock(_mtx);
    std::vector<Order> orders;

    for (auto &locator: _index | std::views::values) {
        if (owner == locator.iterator->getOwner())
            orders.emplace_back(*locator.iterator);
    }
    return orders;
}
