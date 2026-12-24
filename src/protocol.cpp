#include "protocol.hpp"

namespace {
    auto parseInt(std::string_view sv) -> std::optional<int>{
        int rv{};
        auto end = sv.data()+sv.size();
        auto [ptr,ec] = std::from_chars(sv.data(),end,rv);
        if (ec != std::errc{} || ptr != end || rv < 0) return std::nullopt;
        return std::optional{rv};
    }
    auto parseNewOrder(const ClientId owner,const OrderType type,std::string_view sv) -> std::optional<NewOrder> {
        Price price{};
        Quantity qty{};
        auto pos = sv.find(' ');
        if (pos == std::string_view::npos) return std::nullopt;
        {
            auto opt = parseInt(sv.substr(0,pos));
            if (!opt) return std::nullopt;
            qty = *opt;
        }
        sv = sv.substr(pos+1);
        {
            auto opt = parseInt(sv);
            if (!opt) return std::nullopt;
            price = *opt;
        }
        return NewOrder{.owner = owner,.type = type, .qty = qty, .price = price};
    }

}
auto parseCommand(const ClientId owner,std::string_view line) -> std::optional<Command> {
    if (line.empty()) return std::nullopt;

    std::string_view rest{};
    auto sv = line.substr(0,line.find(' '));
    if (sv != line) rest = line.substr(sv.size()+1);

    if (sv == "view")
        return View{};
    if (sv == "trades")
        return Trades{};
    if (sv == "mine")
        return Mine{};
    if (sv == "history")
        return Histories{};
    if (sv == "check") {
        if (auto id = parseInt(rest);
            id.has_value()) return Check{*id};
    }
    if (sv == "cancel") {
        if (auto id = parseInt(rest);
            id.has_value()) return Cancel{*id};
    }

    if (sv == "buy" || sv == "sell") {
        OrderType type = sv == "buy"? BUY : SELL;
       return parseNewOrder(owner,type,rest);
    }
    return std::nullopt;
}
auto describeResult(const OrderBook &book, Id id, Quantity original) -> std::string {
    if (auto order = book.find(id); order.has_value()) {
        auto qty = order->getQuantity();
        auto price = order->getPrice();
        auto type = order->getTypeString();
        if (qty == original)
            return std::format("ACK id={} side={} qty={} price={}\n", id,type,qty,price);
        return std::format("PARTIAL id={} filled={} resting={} price={}\n", id, original - qty, qty,price);
    }
    return std::format("FILLED id={} qty={} avg=\n", id, original,original); //TODO avg
}
auto toOrder(const NewOrder& order) -> Order {
    return Order{order.owner,order.type,order.qty,order.price};
}
auto formatOrder(const Order& order) -> std::string {
    return std::format("ORDER id={} side={} qty={} price={}\n",
        std::to_string(order.getId()),
        order.getTypeString(),
        std::to_string(order.getQuantity()),
        std::to_string(order.getPrice()));

}
auto formatTrade(const Trade& trade) -> std::string {
    return std::format("TRADE time={} qty={} price={}\n",
        trade.getLocalTime(),
         std::to_string(trade.qty),
         std::to_string(trade.price));
}

auto formatHistory(ClientId owner,const History &history) -> std::string {
    auto isBuyer = history.buyer == owner;
    return std::format("{} id={} qty={} price={} time={}\n",
        isBuyer? "BOUGHT" : "SOLD",
        isBuyer? history.buyId : history.sellId,
        history.qty,
        history.price,
        history.getLocalTime());
}

auto formatLevel(const OrderType type, const Level &level) -> std::string {
    return std::format("{} price={} qty={} orders={}\n",
        type == BUY? "BID" : "ASK",
        std::to_string(level.price),
        std::to_string(level.qty),
        std::to_string(level.orders));
}
