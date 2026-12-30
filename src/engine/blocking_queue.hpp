#pragma once
#include <optional>
#include <queue>
#include <mutex>
#include <condition_variable>

#include "book/common.hpp"
#include "server/protocol.hpp"
#include "server/session.hpp"
#include "server/sessions.hpp"

template<typename T>
class BlockingQueue {
public:
    auto push(T item) -> void {
        std::scoped_lock lock(_mtx);

        _items.push(item);
        _mtx.unlock();
        _cv.notify_one();
    }
    auto pop()-> std::optional<T> {
        std::unique_lock lock(_mtx);

        _cv.wait(lock, [&]() {
            while (!(_closed || !_items.empty())) // can I stop waiting?
                _cv.wait(lock); // can't? -> sleep
        });
        if (_items.empty()) return std::nullopt;

        auto item = std::move(_items.front());
        _items.pop();
        return item;
    }
    auto close() -> void {
        std::scoped_lock lock(_mtx);

        _closed = true;
        _cv.notify_all();
    }
private:
    std::queue<T> _items;
    std::mutex _mtx;
    std::condition_variable _cv;
    bool _closed{};
};
struct Work{ClientId client;Command command;};
auto run(BlockingQueue<Work>& queue, OrderBook& book,Sessions& sessions) -> void {
    while (true) {
        auto work = queue.pop();
        if (!work) return;

        execute(work->command,work->client,sessions,book);
    }
}
