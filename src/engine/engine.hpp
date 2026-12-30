#pragma once
#include "blocking_queue.hpp"
#include "book/order_book.hpp"
#include "server/protocol.hpp"
#include "server/sessions.hpp"

#include <optional>

struct Work{ClientId client;std::optional<Command> command;};
auto run(BlockingQueue<Work>& queue, OrderBook& book,Sessions& sessions) -> void;