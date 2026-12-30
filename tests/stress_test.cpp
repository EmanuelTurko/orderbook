// Stress test for the whole server: many clients at once, one engine thread that owns the book.
// cmake -S . -B build-tsan -DOB_TSAN=ON -DCMAKE_BUILD_TYPE=Debug
// cmake --build build-tsan -j
// setarch -R ./build-tsan/OB_TESTS
#include <barrier>
#include <charconv>
#include <map>
#include <random>
#include <set>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include "../src/engine/engine.hpp"
#include "../src/network/line_buffer.hpp"
#include "../src/server/session.hpp"

namespace {
    constexpr int CLIENTS = 8;
    constexpr int COMMANDS = 500;

    // The number behind " key=" in a reply
    auto number(const std::string& line, const std::string& key) -> int {
        const auto pos = line.find(" " + key + "=");
        EXPECT_NE(pos, std::string::npos) << key << " is missing in: " << line;
        int value{-1};
        if (pos != std::string::npos)
            std::from_chars(line.data() + pos + key.size() + 2, line.data() + line.size(), value);
        return value;
    }

    // A client that knows its own orders only from the messages it gets.
    // If a message is lost, doubled or out of order, its picture no longer fits the book.
    class TestClient {
    public:
        explicit TestClient(FileDescriptor fd) : _fd(std::move(fd)) { read(); /* WELCOME */ }

        auto ask(const std::string& line) -> std::string {
            sendAll(_fd, line + "\n");
            while (true) {
                const auto reply = read();
                if (reply.empty()) {
                    ADD_FAILURE() << "the server hung up after: " << line;
                    return {};
                }
                if (!reply.starts_with("FILL ")) {
                    learn(reply);
                    return reply;
                }
                fill(reply);
            }
        }

        // Asks `mine` and compares every order with its own picture
        auto compareWithTheBook() -> void {
            std::map<Id, int> book;
            for (auto line = ask("mine"); !line.empty() && line != "END"; line = read())
                book[number(line, "id")] = number(line, "qty");
            EXPECT_EQ(book, resting);
        }

        std::map<Id, int> resting; // id -> open quantity
        std::vector<Id> ids;       // every id it ever got
        long long traded{};

    private:
        auto read() -> std::string {
            while (true) {
                if (auto line = _lines.nextLine()) return std::string(*line);
                std::string buf(512, '\0');
                const auto n = ::recv(_fd.get(), buf.data(), buf.size(), 0);
                if (n <= 0) return {};
                _lines.append({buf.data(), static_cast<std::size_t>(n)});
            }
        }

        auto fill(const std::string& line) -> void {
            const auto id = number(line, "id"), qty = number(line, "qty");
            ASSERT_TRUE(resting.contains(id)) << "FILL for an order without an ACK: " << line;
            traded += qty;
            resting[id] -= qty;
            EXPECT_EQ(resting[id], number(line, "remaining")) << line;
            if (resting[id] == 0) resting.erase(id);
        }

        auto learn(const std::string& line) -> void {
            if (line.starts_with("ACK ") || line.starts_with("MODIFIED ")) resting[number(line, "id")] = number(line, "qty");
            if (line.starts_with("FILLED ")) {
                traded += number(line, "qty");
                resting.erase(number(line, "id"));
            }
            if (line.starts_with("PARTIAL ")) {
                traded += number(line, "filled");
                resting[number(line, "id")] = number(line, "resting");
            }
            if (line.starts_with("CANCELLED ")) {
                EXPECT_EQ(resting[number(line, "id")], number(line, "qty")) << line;
                resting.erase(number(line, "id"));
            }
        }

        FileDescriptor _fd;
        LineBuffer _lines{};
    };
}

TEST(Stress, EveryClientKnowsTheTruth) {
    OrderBook book;
    Sessions sessions;
    BlockingQueue<Work> queue;
    std::jthread engine{run, std::ref(queue), std::ref(book), std::ref(sessions)};

    std::vector<long long> traded(CLIENTS);
    std::vector<std::vector<Id>> ids(CLIENTS);
    {
        std::barrier everyoneIsDone{CLIENTS};
        std::vector<std::jthread> server, clients; // after the barrier, so they join before it is gone
        for (int c = 0; c < CLIENTS; ++c) {
            int fds[2];
            ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
            server.emplace_back(handleClient, c, FileDescriptor{fds[0]}, std::ref(queue), std::ref(sessions));
            clients.emplace_back([&, c, fd = FileDescriptor{fds[1]}]() mutable {
                TestClient me{std::move(fd)};
                std::mt19937 rng(static_cast<unsigned>(c) * 7919u + 1);
                const auto roll = [&](int from, int to) { return std::uniform_int_distribution{from, to}(rng); };

                for (int i = 0; i < COMMANDS; ++i) {
                    const auto action = me.ids.empty() ? 9 : roll(0, 9);
                    const auto qty = std::to_string(roll(1, 20)), price = std::to_string(roll(95, 105));
                    const auto old = me.ids.empty() ? "" : std::to_string(me.ids[roll(0, static_cast<int>(me.ids.size()) - 1)]);
                    if (action == 0) me.ask("cancel " + old);
                    else if (action == 1) me.ask("modify " + old + " " + qty + " " + price);
                    else {
                        const auto reply = me.ask((roll(0, 1) ? "buy " : "sell ") + qty + " " + price);
                        me.ids.push_back(number(reply, "id"));
                    }
                }
                everyoneIsDone.arrive_and_wait(); // no new trades after this
                me.compareWithTheBook();
                traded[c] = me.traded;
                ids[c] = me.ids;
            });
        }
    } // clients hang up, then all threads join here
    queue.close();
    engine.join();

    // Only this thread is left, so from here on it may read the book
    const auto tape = book.trades();
    ASSERT_FALSE(tape.empty());
    ASSERT_LT(tape.size(), 10'000u) << "the tape is full, so the sums below can't fit";
    for (int c = 0; c < CLIENTS; ++c) {
        long long sum = 0;
        for (const auto& t : tape)
            if (t.buyer == c || t.seller == c) sum += t.qty;
        EXPECT_EQ(sum, traded[c]) << "client " << c;
    }
    for (const auto& t : tape) EXPECT_NE(t.buyer, t.seller) << "self-trade at price " << t.price;

    std::set<Id> all;
    std::size_t count = 0;
    for (const auto& list : ids) {
        all.insert(list.begin(), list.end());
        count += list.size();
    }
    EXPECT_EQ(all.size(), count) << "two orders have the same id";

    // The price levels and the index hold the same orders
    long long levelOrders = 0, levelQty = 0, bookOrders = 0, bookQty = 0;
    const auto [asks, bids] = book.depth();
    for (const auto* side : {&asks, &bids})
        for (const auto& level : *side) {
            levelOrders += level.orders;
            levelQty += level.qty;
        }
    const auto orders = book.get();
    for (const auto& [id, order] : orders) {
        ++bookOrders;
        bookQty += order.getQuantity();
    }
    EXPECT_EQ(levelOrders, bookOrders);
    EXPECT_EQ(levelQty, bookQty);

    // A bid >= an ask may only be left if both belong to the same client
    for (const auto& [bidId, bid] : orders)
        for (const auto& [askId, ask] : orders)
            if (bid.getSide() == Side::BUY && ask.getSide() == Side::SELL && bid.getPrice() >= ask.getPrice())
                EXPECT_EQ(bid.getOwner(), ask.getOwner()) << "bid " << bidId << " and ask " << askId << " should have traded";
}
