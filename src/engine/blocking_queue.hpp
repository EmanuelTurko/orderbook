#pragma once
#include <optional>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <utility>

template<typename T>
class BlockingQueue {
public:
    auto push(T item) -> void {
        std::scoped_lock lock(_mtx);

        _items.push(std::move(item));
        _cv.notify_one();
    }
    auto pop()-> std::optional<T> {
        std::unique_lock lock(_mtx);

        _cv.wait(lock, [&]() { return _closed || !_items.empty(); }); // can I stop waiting?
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
