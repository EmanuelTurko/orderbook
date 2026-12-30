#pragma once
#include "blocking_queue.hpp"
#include "book/order_book.hpp"
#include "server/protocol.hpp"
#include "server/sessions.hpp"

struct Work{ClientId client;Command command;};
auto run(BlockingQueue<Work>& queue, OrderBook& book,Sessions& sessions) -> void;