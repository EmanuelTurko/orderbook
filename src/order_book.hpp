#pragma once

#include "order.hpp"
#include "common.hpp"

#include <atomic>
#include <unordered_map>
#include <cassert>
#include <vector>
#include <mutex>

enum class RemoveResult{Removed,NotFound,NotOwner};
struct CancelResult{RemoveResult status; std::optional<Quantity> qty;};
struct Level{ Price price; Quantity qty; int orders;};
struct Depth{ std::vector<Level> asks; std::vector<Level> bids;};
using Iterator = std::unordered_map<Id,Order>::iterator;
class OrderBook {
public:
    OrderBook() = default;
    explicit OrderBook(Order &incoming) {
        add(incoming);
    }

    auto add(Order& incoming) -> Id;
    auto remove(ClientId owner,Id id) -> RemoveResult;
    auto cancel(ClientId owner,Id id) -> CancelResult;
    auto get() const -> std::unordered_map< Id,Order>;
    auto getOrdersOf(ClientId owner) const -> std::vector<Order>;
    auto trades() const -> std::vector<Trade>;
    auto getHistoryOf(ClientId owner) const -> std::vector<History>;
    auto find(Id id) const -> std::optional<Order>;
    auto depth() const -> Depth;
private:
    auto remove(Id id) -> bool;
    auto match(Order &incoming) -> void;
    template<OrderType T>
    auto isBetterPrice(Price candidate,Price best) -> bool;
    template<OrderType T>
    auto canTrade(Price resting,Price incoming) -> bool;
    template<OrderType T>
    auto findBestMatch(const Order& incoming) -> Iterator;
    template<OrderType T>
    auto executeTrade(Order &incoming, Iterator it) -> Quantity;
    template<OrderType T>
    auto match(Order &incoming) -> void;
    template<OrderType T>
    auto recordTrade(const Order&,const Order&,Quantity qty,Price price) -> void;

    std::unordered_map<Id, Order> _orderBook{};
    std::vector<Trade> _trades{};
    std::atomic<int> _id{};
    mutable std::mutex _mtx;
};
