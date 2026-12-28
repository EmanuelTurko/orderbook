#pragma once

#include <string_view>
#include <variant>

#include "order_book.hpp"

struct NewOrder{ClientId owner;OrderType type;Quantity qty;Price price;};
struct Modify{Id id;Quantity qty;Price price;};
struct View{};
struct Trades{};
struct Mine{};
struct Cancel {Id id;};
struct Check {Id id;};
struct Histories{};
using Command = std::variant<NewOrder,Modify,View,Trades,Mine,Cancel,Check,Histories>;

auto parseCommand(ClientId owner,std::string_view line) -> std::optional<Command>;
auto describeResult(std::string_view type,Price price,const OrderBook::AddResult& ar) -> std::string;
auto toOrder(const NewOrder& order) -> Order;
auto formatOrder(const Order& order) -> std::string;
auto formatTrade(const Trade& trade) -> std::string;
auto formatHistory(ClientId owner,const History& history) -> std::string;
auto formatLevel(OrderType type,const OrderBook::Level& level) -> std::string;
