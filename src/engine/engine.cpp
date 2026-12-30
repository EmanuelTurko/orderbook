#include "engine.hpp"
#include "server/session.hpp"

auto run(BlockingQueue<Work>& queue, OrderBook& book,Sessions& sessions) -> void {
    while (true) {
        auto work = queue.pop();
        if (!work) return;

        execute(work->command,work->client,sessions,book);
    }
}
