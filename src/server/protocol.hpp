#pragma once

#include <string_view>
#include <variant>

#include "../book/order_book.hpp"

struct NewOrder{ClientId owner;Side side;Quantity qty;Price price;TimeInForce tif = TimeInForce::GTC;};
struct Modify{Id id;Quantity qty;Price price;};
struct View{};
struct Trades{};
struct Mine{};
struct Cancel {Id id;};
struct Check {Id id;};
struct Histories{};
using Command = std::variant<NewOrder,Modify,View,Trades,Mine,Cancel,Check,Histories>;

auto parseCommand(ClientId owner,std::string_view line) -> std::optional<Command>;
auto describeResult(std::string_view side,Price price,const OrderBook::AddResult& ar,TimeInForce tif = TimeInForce::GTC) -> std::string;
auto toOrder(const NewOrder& order) -> Order;
auto formatOrder(const Order& order) -> std::string;
auto formatTrade(const Trade& trade) -> std::string;
auto formatHistory(ClientId owner,const History& history) -> std::string;
auto formatLevel(Side side,const OrderBook::Level& level) -> std::string;
auto formatFill(const OrderBook::Fill& fill) -> std::string;
