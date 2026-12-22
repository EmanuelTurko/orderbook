#pragma once

#include <string_view>
#include <variant>

#include "order_book.hpp"

struct NewOrder{OrderType type;Quantity qty;Price price;};
struct View{};
struct Trades{};
struct Cancel {Id id;};
struct Check {Id id;};
using Command = std::variant<NewOrder,View,Trades,Cancel,Check>;

auto parseCommand(std::string_view line) -> std::optional<Command>;
auto describeResult(const OrderBook &book, Id id, Quantity original) -> std::string;
auto toOrder(const NewOrder& order) -> Order;
auto formatOrder(const Order& order) -> std::string;
auto formatTrade(const Trade& trade) -> std::string;