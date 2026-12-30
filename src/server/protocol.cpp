#include "protocol.hpp"
#include <limits>
namespace {
    constexpr auto BID = "BID";
    constexpr auto ASK = "ASK";
    constexpr auto FILL = "FILL";
    constexpr auto BOUGHT = "BOUGHT";
    constexpr auto SOLD = "SOLD";
    constexpr auto ORDER = "ORDER";
    constexpr auto TRADE = "TRADE";
    constexpr auto view = "view";
    constexpr auto trades = "trades";
    constexpr auto mine = "mine";
    constexpr auto history = "history";
    constexpr auto check = "check";
    constexpr auto cancel = "cancel";
    constexpr auto modify = "modify";
    constexpr auto buy = "buy";
    constexpr auto sell = "sell";
    struct QtyPrice{Quantity qty;Price price;};
    auto parseInt(std::string_view sv) -> std::optional<int>{
        int rv{};
        auto end = sv.data()+sv.size();
        auto [ptr,ec] = std::from_chars(sv.data(),end,rv);
        if (ec != std::errc{} || ptr != end || rv < 0) return std::nullopt;
        return std::optional{rv};
    }
    auto parseQtyPrice(std::string_view sv) -> std::optional<QtyPrice> {
        Price price{};
        Quantity qty{};
        const auto pos = sv.find(' ');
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
        return QtyPrice{qty,price};
    }
    auto parseNewOrder(const ClientId owner,const Side side,std::string_view sv) -> std::optional<NewOrder> {
        if (sv.ends_with(" market")) {
            sv.remove_suffix(7);
            const auto qty = parseInt(sv);
            if (!qty) return std::nullopt;

            const Price price = side == Side::BUY? std::numeric_limits<Price>::max() : 1;
            return NewOrder{owner,side,*qty,price,TimeInForce::IOC};
        }
        TimeInForce tif = TimeInForce::GTC;
        if (sv.ends_with(" ioc")) {
            sv.remove_suffix(4);
            tif = TimeInForce::IOC;
        }
        const auto values = parseQtyPrice(sv);
        if (!values) return std::nullopt;

        return NewOrder{owner,side,values->qty,values->price,tif};
    }
    auto parseModify(std::string_view sv) -> std::optional<Modify> {
        const auto pos = sv.find(' ');
        if (pos == std::string_view::npos) return std::nullopt;

        const auto id = parseInt(sv.substr(0,pos));
        const auto values = parseQtyPrice(sv.substr(pos+1));
        if (!id || !values) return std::nullopt;

        return Modify{*id,values->qty,values->price};
    }
}
auto parseCommand(const ClientId owner,std::string_view line) -> std::optional<Command> {
    if (line.empty()) return std::nullopt;

    std::string_view rest{};
    const auto sv = line.substr(0,line.find(' '));
    if (sv != line) rest = line.substr(sv.size()+1);

    if (sv == view)
        return View{};
    if (sv == trades)
        return Trades{};
    if (sv == mine)
        return Mine{};
    if (sv == history)
        return Histories{};
    if (sv == modify)
        return parseModify(rest);
    if (sv == check) {
        if (const auto id = parseInt(rest);
            id.has_value()) return Check{*id};
    }
    if (sv == cancel) {
        if (const auto id = parseInt(rest);
            id.has_value()) return Cancel{*id};
    }
    if (sv == buy || sv == sell) {
        const Side type = sv == buy? Side::BUY : Side::SELL;
       return parseNewOrder(owner,type,rest);
    }
    return std::nullopt;
}
auto describeResult(std::string_view side,const Price price,const OrderBook::AddResult& ar,const TimeInForce tif) -> std::string {
    const auto filled = ar.mr.tr.filled;
    const auto remaining = ar.mr.remaining;
    if (filled == 0)
        return tif == TimeInForce::GTC?
    std::format("ACK id={} side={} qty={} price={}\n", ar.id,side,remaining,price) :
    std::format("CANCELLED id={} qty={}\n",ar.id,remaining);
    if (remaining == 0)
        return std::format("FILLED id={} qty={} avg={:.2f}\n", ar.id, filled+remaining,static_cast<double>(ar.mr.tr.notional) / filled);
    return tif == TimeInForce::GTC?
    std::format("PARTIAL id={} filled={} resting={} price={}\n", ar.id, filled,remaining,price):
    std::format("PARTIAL id={} filled={} cancelled={}\n", ar.id, filled,remaining);
}
auto toOrder(const NewOrder& order) -> Order {
    return Order{order.owner,order.side,order.qty,order.price,order.tif};
}
auto formatOrder(const Order& order) -> std::string {
    return std::format("{} id={} side={} qty={} price={}\n",
        ORDER,
        order.getId(),
        order.getSideString(),
        order.getQuantity(),
        order.getPrice());

}
auto formatTrade(const Trade& trade) -> std::string {
    return std::format("{} time={} qty={} price={}\n",
        TRADE,
        trade.getLocalTime(),
         trade.qty,
         trade.price);
}

auto formatHistory(ClientId owner,const History &history) -> std::string {
    auto isBuyer = history.buyer == owner;
    return std::format("{} id={} qty={} price={} time={}\n",
        isBuyer? BOUGHT : SOLD,
        isBuyer? history.buyId : history.sellId,
        history.qty,
        history.price,
        history.getLocalTime());
}

auto formatLevel(const Side side, const OrderBook::Level &level) -> std::string {
    return std::format("{} price={} qty={} orders={}\n",
        side == Side::BUY? BID: ASK,
        level.price,
        level.qty,
        level.orders);
}

auto formatFill(const OrderBook::Fill &fill) -> std::string {
    return std::format("{} id={} qty={} price={} remaining={}\n",
    FILL,
    fill.id,
    fill.qty,
    fill.price,
    fill.remaining);
}
