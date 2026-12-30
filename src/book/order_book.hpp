#pragma once

#include "order.hpp"
#include "common.hpp"

#include <atomic>
#include <unordered_map>
#include <vector>
#include <mutex>
#include <list>
#include <map>
#include <deque>

class OrderBook {
public:
    enum class RemoveStatus { Removed, NotFound, NotOwner };

    enum class ModifyStatus { Modified, NotFound, NotOwner };

    struct Fill {
        ClientId owner;
        Id id;
        Quantity qty;
        Price price;
        Quantity remaining;
    };
    struct CancelResult {
        RemoveStatus status{};
        std::optional<Quantity> qty;
    };
    struct TradeResult {
        Quantity filled;
        std::int64_t notional;
    }; // Notional -> sum of qty*price
    struct MatchResult {
        Quantity remaining;
        TradeResult tr;
        std::vector<Fill> fills;
    };
    struct ModifyResult {
        ModifyStatus status{};
        MatchResult mr{};
    };
    struct AddResult {
        Id id;
        MatchResult mr;
    };

    struct Level {
        Price price;
        Quantity qty;
        int orders;
    };
    struct Depth {
        std::vector<Level> asks;
        std::vector<Level> bids;
    };

    OrderBook() = default;

    auto add(Order &incoming) -> AddResult;

    auto cancel(ClientId owner, Id id) -> CancelResult;

    auto modify(ClientId owner, Id id, Quantity qty, Price price) -> ModifyResult;

    auto find(Id id) const -> std::optional<Order>;

    auto get() const -> std::unordered_map<Id, Order>;

    auto getOrdersOf(ClientId owner) const -> std::vector<Order>;

    auto depth() const -> Depth;

    auto trades() const -> std::vector<Trade>;

    auto getHistoryOf(ClientId owner) const -> std::vector<History>;

private:
    using Queue = std::list<Order>;
    using enum Side;

    struct Locator {
        Side type{};
        Price price{};
        Queue::iterator iterator;
    };


    auto insertResting(const Order &order) -> void;

    auto eraseResting(Id id) -> void;

    auto matchAndInsert(Order &incoming) -> MatchResult;

    template<Side T>
    auto opposite() -> auto &;

    template<Side T>
    auto canTrade(Price resting, Price incoming) -> bool;

    template<Side T>
    auto recordTrade(const Order &, const Order &, Quantity qty, Price price) -> void;

    template<Side T>
    auto findBestMatch(const Order &incoming) -> Order *;

    template<Side T>
    auto executeTrade(Order &incoming, Order &resting) -> TradeResult;

    template<Side T>
    auto match(Order &incoming) -> MatchResult;

    auto match(Order &incoming) -> MatchResult;


    // std::map uses std::less<T> as a sorting rule by default, std::greater<T> changes the sorting rule.
    std::map<Price, Queue, std::greater<> > _bids;
    std::map<Price, Queue> _asks;
    std::unordered_map<Id, Locator> _locator;
    std::deque<Trade> _trades{};
    std::atomic<int> _id{};
    mutable std::mutex _mtx;
    static constexpr std::size_t MAX_TRADES = 10'000;
};
