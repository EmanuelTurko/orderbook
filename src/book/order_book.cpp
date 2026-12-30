#include "order_book.hpp"

#include <functional>
#include <ranges>
#include <utility>

auto OrderBook::insertResting(const Order &order) -> void {
    const auto price = order.getPrice();
    const auto type = order.getSide();

    auto &queue = type == BUY ? _bids[price] : _asks[price];
    const auto iterator = queue.insert(queue.end(), order);
    _locator[order.getId()] = Locator{type, price, iterator};
}

auto OrderBook::eraseResting(const Id id) -> void {
    const auto it = _locator.find(id);
    if (it == _locator.end()) return;

    auto &[side, price, iterator] = it->second;
    auto &queue = side == BUY ? _bids[price] : _asks[price];
    queue.erase(iterator);

    if (queue.empty()) {
        if (side == BUY)
            _bids.erase(price);
        else _asks.erase(price);
    }
    _locator.erase(it);
}

auto OrderBook::matchAndInsert(Order &incoming) -> MatchResult {
    const auto result = match(incoming);
    if (incoming.getQuantity() != 0 && incoming.getTimeInForce() == TimeInForce::GTC )
        insertResting(incoming);

    return result;
}

template<Side T>
auto OrderBook::opposite() -> auto & {
    if constexpr (T == BUY) return _asks;
    else return _bids;
}

template<>
auto OrderBook::canTrade<Side::BUY>(Price resting, Price incoming) -> bool {
    return resting <= incoming;
}

template<>
auto OrderBook::canTrade<Side::SELL>(Price resting, Price incoming) -> bool {
    return incoming <= resting;
}

// Incoming is the buyer: append it to the tape with buy/sell ids in the right slots
template<>
auto OrderBook::recordTrade<Side::BUY>(const Order &buyer, const Order &seller, Quantity qty, Price price) -> void {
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
auto OrderBook::recordTrade<Side::SELL>(const Order &seller, const Order &buyer, Quantity qty, Price price) -> void {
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

template<Side T>
auto OrderBook::findBestMatch(const Order &incoming) -> Order * {
    for (auto &[price,queue]: opposite<T>()) {
        if (!canTrade<T>(price, incoming.getPrice()))
            return nullptr;

        for (auto &order: queue) {
            if (order.getOwner() == incoming.getOwner())
                continue;

            return &order;
        }
    }
    return nullptr;
}

template<Side T>
auto OrderBook::executeTrade(Order &incoming, Order &resting) -> TradeResult {
    const auto quantity = std::min(incoming.getQuantity(), resting.getQuantity());
    const auto price = resting.getPrice();
    recordTrade<T>(incoming, resting, quantity, price);
    if (_trades.size() > MAX_TRADES)
        _trades.pop_front();

    incoming.reduceQuantity(quantity);
    if (resting.reduceQuantity(quantity) == 0)
        eraseResting(resting.getId());

    return {quantity, static_cast<std::int64_t>(quantity) * price};
}

// Keeps trading until the incoming order is filled or nothing crosses anymore
template<Side T>
auto OrderBook::match(Order &incoming) -> MatchResult {
    assert(incoming.getSide() == T);
    MatchResult mr{};
    while (incoming.getQuantity() > 0) {
        auto *order = findBestMatch<T>(incoming);
        if (!order) break;

        Fill fill{order->getOwner(), order->getId(), 0, order->getPrice(), order->getQuantity()};
        auto result = executeTrade<T>(incoming, *order);

        mr.tr.filled += result.filled;
        mr.tr.notional += result.notional;
        fill.qty = result.filled;
        fill.remaining -= result.filled;
        mr.fills.emplace_back(fill);
    }
    mr.remaining = incoming.getQuantity();
    return mr;
}

// Runtime side -> compile-time side dispatch
auto OrderBook::match(Order &incoming) -> MatchResult {
    return incoming.getSide() == BUY ? match<BUY>(incoming) : match<SELL>(incoming);
}

auto OrderBook::add(Order &incoming) -> AddResult {
    std::scoped_lock lock(_mtx);
    const auto id = _id.fetch_add(1);
    incoming.setId(id);

    return {id, matchAndInsert(incoming)};
}

auto OrderBook::cancel(const ClientId owner, const Id id) -> CancelResult {
    std::scoped_lock lock(_mtx);
    const auto it = _locator.find(id);

    if (it == _locator.end())
        return {RemoveStatus::NotFound, std::nullopt};
    if (owner != it->second.iterator->getOwner())
        return {RemoveStatus::NotOwner, std::nullopt};

    auto qty = it->second.iterator->getQuantity();
    eraseResting(id);
    return {RemoveStatus::Removed, qty};
}

auto OrderBook::modify(ClientId owner, Id id, Quantity qty, Price price) -> ModifyResult {
    std::scoped_lock lock(_mtx);
    const auto it = _locator.find(id);
    if (it == _locator.end()) return {ModifyStatus::NotFound};


    const auto& order = it->second.iterator;
    const auto type = order->getSide();
    if (order->getOwner() != owner) return {ModifyStatus::NotOwner};
    if (order->getPrice() == price && qty <= order->getQuantity()) {
        order->setQuantity(qty);
        return {ModifyStatus::Modified,{qty,{},{}}};
    }

    eraseResting(id);
    Order o{owner,type,qty,price};
    o.setId(id);
    return {ModifyStatus::Modified,matchAndInsert(o)};
}

auto OrderBook::find(const Id id) const -> std::optional<Order> {
    std::scoped_lock lock(_mtx);

    if (const auto it = _locator.find(id); it != _locator.end())
        return *it->second.iterator;
    return std::nullopt;
}

auto OrderBook::get() const -> std::unordered_map<Id, Order> {
    std::scoped_lock lock(_mtx);
    std::unordered_map<Id, Order> m{};

    for (const auto &[id,locator]: _locator)
        m.emplace(id, *locator.iterator);
    return m;
}

auto OrderBook::getOrdersOf(const ClientId owner) const -> std::vector<Order> {
    std::scoped_lock lock(_mtx);
    std::vector<Order> orders;

    for (auto &locator: _locator | std::views::values) {
        if (owner == locator.iterator->getOwner())
            orders.emplace_back(*locator.iterator);
    }
    return orders;
}

auto OrderBook::depth() const -> Depth {
    std::scoped_lock lock(_mtx);
    Depth d;

    for (const auto &[price,queue]: _bids) {
        Level l{price, 0, 0};
        for (const auto &order: queue) {
            l.qty += order.getQuantity();
            l.orders++;
        }
        d.bids.emplace_back(l);
    }
    for (const auto &[price,queue]: _asks | std::views::reverse) {
        Level l{price, 0, 0};
        for (const auto &order: queue) {
            l.qty += order.getQuantity();
            l.orders++;
        }
        d.asks.emplace_back(l);
    }
    return d;
}

auto OrderBook::trades() const -> std::vector<Trade> {
    std::scoped_lock lock(_mtx);
    return {_trades.begin(),_trades.end()};
}

auto OrderBook::getHistoryOf(ClientId owner) const -> std::vector<History> {
    std::vector<Trade> trades;
    std::scoped_lock lock(_mtx);
    for (const auto &trade: _trades | std::views::filter([&](const auto &t) {
        return t.seller == owner || t.buyer == owner;
    }))
        trades.emplace_back(trade);
    return trades;
}
