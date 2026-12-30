#include "engine.hpp"
#include "server/session.hpp"

auto run(BlockingQueue<Work>& queue, OrderBook& book,Sessions& sessions) -> void {
    while (true) {
        auto work = queue.pop();
        if (!work) return;
        if (!work->command) {
            sessions.send(work->client, errorCodeStr(ErrorCode::INVALID_COMMAND));
            continue;
        }

        execute(*work->command,work->client,sessions,book);
    }
}
