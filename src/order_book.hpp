#pragma once

#include "order.hpp"
#include "common.hpp"

#include <atomic>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <list>
#include <map>

class OrderBook {
public:
    enum class RemoveResult{Removed,NotFound,NotOwner};
    struct CancelResult{RemoveResult status{}; std::optional<Quantity> qty;};
    struct Level{ Price price; Quantity qty; int orders;};
    struct Depth{ std::vector<Level> asks; std::vector<Level> bids;};
    struct TradeResult{Quantity filled; std::int64_t notional;};// Notional -> sum of qty*price
    struct MatchResult{Quantity remaining; TradeResult tr;};
    struct AddResult{Id id; MatchResult mr;};


    OrderBook() = default;

    auto add(Order& incoming) -> AddResult;
    auto cancel(ClientId owner,Id id) -> CancelResult;
    auto get() const -> std::unordered_map< Id,Order>;
    auto getOrdersOf(ClientId owner) const -> std::vector<Order>;
    auto trades() const -> std::vector<Trade>;
    auto getHistoryOf(ClientId owner) const -> std::vector<History>;
    auto find(Id id) -> std::optional<Order>;
    auto depth() const -> Depth;
private:
    auto match(Order &incoming) -> MatchResult;
    template<OrderType T>
    auto isBetterPrice(Price candidate,Price best) -> bool;
    template<OrderType T>
    auto canTrade(Price resting,Price incoming) -> bool;
    template<OrderType T>
    auto findBestMatch(const Order& incoming) -> Order*;
    template<OrderType T>
    auto executeTrade(Order &incoming, Order& resting) -> TradeResult;
    template<OrderType T>
    auto match(Order &incoming) -> MatchResult;
    template<OrderType T>
    auto recordTrade(const Order&,const Order&,Quantity qty,Price price) -> void;

    std::unordered_map<Id, Order> _orderBook{};
    std::vector<Trade> _trades{};
    std::atomic<int> _id{};
    mutable std::mutex _mtx;

    using Queue = std::list<Order>;
    using Iterator = std::unordered_map<Id,Order>::iterator;
    struct Locator{OrderType type{};Price price{};Queue::iterator iterator;};

    // std::map uses std::less<T> as a sorting rule by default, std::greater<T> changes the sorting rule.
    std::map<Price,Queue,std::greater<>> _bids;
    std::map<Price,Queue> _asks;
    std::unordered_map<Id, Locator> _index;

    auto insertResting(const Order& order) -> void;
    auto eraseResting(Id id) -> void;
    template<OrderType T>
    auto opposite() -> auto&;



};