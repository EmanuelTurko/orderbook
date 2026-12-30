#include <chrono>
#include <future>
#include <netinet/in.h>
#include <optional>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include "../src/engine/engine.hpp"
#include "../src/network/line_buffer.hpp"
#include "../src/network/tcp_listener.hpp"
#include "../src/server/session.hpp"

using namespace std::chrono_literals;

// ---------- BlockingQueue ----------

TEST(BlockingQueueTest, FirstInFirstOut) {
    BlockingQueue<int> queue;
    for (int i = 0; i < 5; ++i) queue.push(i);
    for (int i = 0; i < 5; ++i) EXPECT_EQ(queue.pop(), i);
}

TEST(BlockingQueueTest, PopWaitsForAnItem) {
    BlockingQueue<int> queue;
    auto item = std::async(std::launch::async, [&] { return queue.pop(); });
    EXPECT_EQ(item.wait_for(50ms), std::future_status::timeout) << "pop returned although the queue is empty";
    queue.push(7);
    const bool woke = item.wait_for(3s) == std::future_status::ready;
    EXPECT_TRUE(woke) << "push has to notify";
    if (!woke) queue.close(); // so that the test can end
    EXPECT_EQ(item.get(), 7);
}

TEST(BlockingQueueTest, CloseHandsOutWhatIsLeft) {
    BlockingQueue<int> queue;
    queue.push(1);
    queue.push(2);
    queue.close();
    EXPECT_EQ(queue.pop(), 1);
    EXPECT_EQ(queue.pop(), 2);
    EXPECT_EQ(queue.pop(), std::nullopt);
    EXPECT_EQ(queue.pop(), std::nullopt); // still closed
}

TEST(BlockingQueueTest, CloseWakesEveryoneWhoWaits) {
    BlockingQueue<int> queue;
    std::vector<std::future<std::optional<int>>> waiting;
    for (int i = 0; i < 3; ++i) waiting.push_back(std::async(std::launch::async, [&] { return queue.pop(); }));
    std::this_thread::sleep_for(30ms);
    queue.close();
    for (auto& w : waiting) {
        const bool woke = w.wait_for(3s) == std::future_status::ready;
        EXPECT_TRUE(woke) << "close has to use notify_all";
        while (w.wait_for(10ms) != std::future_status::ready) queue.close(); // so that the test can end
        EXPECT_EQ(w.get(), std::nullopt);
    }
}

// Every item arrives exactly once, and the items of one producer stay in their order
TEST(BlockingQueueTest, ManyProducers) {
    constexpr int producers = 4, items = 5000;
    struct Item { int producer; int number; };
    BlockingQueue<Item> queue;
    std::vector<int> next(producers, 0);

    std::jthread consumer([&] {
        while (const auto item = queue.pop()) {
            EXPECT_EQ(item->number, next[item->producer]);
            ++next[item->producer];
        }
    });
    {
        std::vector<std::jthread> threads;
        for (int p = 0; p < producers; ++p)
            threads.emplace_back([&, p] {
                for (int i = 0; i < items; ++i) queue.push({p, i});
            });
    }
    queue.close();
    consumer.join();
    for (const int n : next) EXPECT_EQ(n, items);
}

// ---------- the engine ----------

namespace {
    auto command(ClientId owner, std::string_view line) -> Command {
        auto c = parseCommand(owner, line);
        EXPECT_TRUE(c.has_value()) << line;
        return std::move(*c);
    }

    // Everything main has, without the listener. Stops by itself, also when a test fails halfway.
    struct Server {
        ~Server() {
            sessions.shutdownAll();
            threads.clear();
            queue.close();
        }
        auto add(ClientId id, FileDescriptor fd) -> void {
            threads.emplace_back(handleClient, id, std::move(fd), std::ref(queue), std::ref(sessions));
        }
        OrderBook book;
        Sessions sessions;
        BlockingQueue<Work> queue;
        std::jthread engine{run, std::ref(queue), std::ref(book), std::ref(sessions)};
        std::vector<std::jthread> threads;
    };
}

TEST(EngineTest, RunsTheCommandAndAnswers) {
    int fds[2];
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_SEQPACKET, 0, fds), 0);
    FileDescriptor ours{fds[0]}, client{fds[1]};
    Server server;
    SessionGuard guard(server.sessions, 1, ours);

    server.queue.push({1, command(1, "sell 5 100")});
    std::string buf(256, '\0');
    const auto n = ::recv(client.get(), buf.data(), buf.size(), 0);
    ASSERT_GT(n, 0);
    EXPECT_EQ(buf.substr(0, static_cast<std::size_t>(n)), "ACK id=0 side=SELL qty=5 price=100\n");
}

// Orders that are already in the queue at shutdown still get into the book
TEST(EngineTest, FinishesTheQueueBeforeItStops) {
    OrderBook book;
    Sessions sessions; // nobody is connected, the answers go nowhere
    BlockingQueue<Work> queue;
    for (int i = 0; i < 100; ++i) queue.push({1, command(1, "buy 1 100")});
    queue.close();
    run(queue, book, sessions); // returns, because the queue is closed
    EXPECT_EQ(book.getOrdersOf(1).size(), 100u);
}

// ---------- one client against the others ----------

namespace {
    auto readLine(const FileDescriptor& fd, LineBuffer& lines) -> std::string {
        while (true) {
            if (auto line = lines.nextLine()) return std::string(*line);
            std::string buf(4096, '\0');
            const auto n = ::recv(fd.get(), buf.data(), buf.size(), 0);
            if (n <= 0) return "nothing";
            lines.append({buf.data(), static_cast<std::size_t>(n)});
        }
    }
}

// A client may send several lines without waiting. The answers have to come in the same order.
TEST(EngineTest, AnswersKeepTheOrderOfTheLines) {
    int fds[2];
    ASSERT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, fds), 0);
    FileDescriptor client{fds[1]};
    Server server;
    server.add(1, FileDescriptor{fds[0]});

    LineBuffer lines;
    readLine(client, lines); // WELCOME
    for (int i = 0; i < 50; ++i) {
        sendAll(client, "buy 1 100\nnonsense\n");
        const auto first = readLine(client, lines), second = readLine(client, lines);
        ASSERT_TRUE(first.starts_with("ACK ")) << "the answer to the second line came first: " << first;
        ASSERT_EQ(second, "ERR INVALID_COMMAND");
    }
}

// Somebody sends commands but never reads the answers. All others must still be served.
TEST(EngineTest, SlowClientDoesNotStopTheMarket) {
    FileDescriptor probe{socket(AF_INET, SOCK_STREAM, 0)}; // asks Linux for a free port
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    socklen_t size = sizeof addr;
    ASSERT_EQ(bind(probe.get(), reinterpret_cast<sockaddr*>(&addr), size), 0);
    ASSERT_EQ(getsockname(probe.get(), reinterpret_cast<sockaddr*>(&addr), &size), 0);
    probe = FileDescriptor{-1};
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    TcpListener listener{std::to_string(ntohs(addr.sin_port))};

    Server server;
    for (int i = 0; i < 5000; ++i) server.queue.push({0, command(0, "buy 1 100")}); // client 0 isn't here yet
    const auto connect = [&](ClientId id, int receiveBuffer) {
        FileDescriptor s{socket(AF_INET, SOCK_STREAM, 0)};
        if (receiveBuffer) setsockopt(s.get(), SOL_SOCKET, SO_RCVBUF, &receiveBuffer, sizeof receiveBuffer);
        const timeval limit{3, 0};
        setsockopt(s.get(), SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof limit);
        EXPECT_EQ(::connect(s.get(), reinterpret_cast<sockaddr*>(&addr), sizeof addr), 0);
        server.add(id, *listener.accept(2s));
        return s;
    };
    FileDescriptor normal = connect(1, 0);
    LineBuffer lines;
    readLine(normal, lines); // WELCOME
    sendAll(normal, "check 0\n");
    readLine(normal, lines); // the engine is through with the 5000 orders
    FileDescriptor slow = connect(0, 4096);

    for (int i = 0; i < 40; ++i) sendAll(slow, "mine\n"); // each answer has 5000 lines
    std::this_thread::sleep_for(50ms);
    sendAll(normal, "sell 1 200\n");
    EXPECT_TRUE(readLine(normal, lines).starts_with("ACK ")) << "the engine is stuck in send";
}
