#include <chrono>
#include <future>
#include <netinet/in.h>
#include <random>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include "../src/book/order_book.hpp"
#include "../src/network/tcp_listener.hpp"
#include "../src/server/session.hpp"
#include "../src/server/sessions.hpp"
#include "../src/network/tcp_client.hpp"
#include "../bot/trader.hpp"

using namespace std::chrono_literals;

namespace {
    // Asks Linux for a port that is free right now.
    auto freePort() -> std::string {
        FileDescriptor s{socket(AF_INET, SOCK_STREAM, 0)};
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        socklen_t size = sizeof addr;
        EXPECT_EQ(bind(s.get(), reinterpret_cast<sockaddr*>(&addr), size), 0);
        EXPECT_EQ(getsockname(s.get(), reinterpret_cast<sockaddr*>(&addr), &size), 0);
        return std::to_string(ntohs(addr.sin_port));
    }

    // The server's end of one connection, controlled by the test.
    struct FakeServer {
        FileDescriptor fd;
        LineBuffer lines{};

        auto say(const std::string& text) -> void { sendAll(fd, text); }
        // The next line that the client sent, empty = it hung up
        auto hear() -> std::string {
            while (true) {
                if (auto line = lines.nextLine()) return std::string(*line);
                std::string buf(256, '\0');
                const auto n = ::recv(fd.get(), buf.data(), buf.size(), 0);
                if (n <= 0) return {};
                lines.append({buf.data(), static_cast<std::size_t>(n)});
            }
        }
    };

    // Connects a TcpClient to a FakeServer.
    struct Connection {
        std::string port = freePort();
        TcpListener listener{port};
        TcpClient client{"127.0.0.1", port};
        FakeServer server{*listener.accept(2s)};
    };
}

// ---------- parseId ----------

TEST(ParseId, FindsTheNumber) {
    EXPECT_EQ(parseId("ACK id=7 side=BUY qty=5 price=100"), 7);
    EXPECT_EQ(parseId("PARTIAL id=1234 filled=3 resting=7 price=100"), 1234);
    EXPECT_EQ(parseId("CANCELLED id=0 qty=5"), 0);
}

TEST(ParseId, NoNumber) {
    EXPECT_EQ(parseId("ERR NOT_FOUND"), std::nullopt);
    EXPECT_EQ(parseId("id="), std::nullopt);
    EXPECT_EQ(parseId("id=abc"), std::nullopt);
    EXPECT_EQ(parseId(""), std::nullopt);
}

// ---------- TcpClient ----------

TEST(TcpClientTest, NobodyListens) {
    EXPECT_THROW(TcpClient("127.0.0.1", freePort()), std::runtime_error);
}

TEST(TcpClientTest, SendLineAddsTheNewline) {
    Connection c;
    ASSERT_TRUE(c.client.sendLine("view"));
    char buf[16];
    ASSERT_EQ(::recv(c.server.fd.get(), buf, sizeof buf, 0), 5);
    EXPECT_EQ(std::string(buf, 5), "view\n");
}

TEST(TcpClientTest, TwoLinesInOnePiece) {
    Connection c;
    c.server.say("first\nsecond\n");
    EXPECT_EQ(c.client.readLine(), "first");
    EXPECT_EQ(c.client.readLine(), "second");
}

TEST(TcpClientTest, LineLongerThanTheBuffer) {
    Connection c;
    const std::string text(1000, 'x');
    c.server.say(text + "\n");
    EXPECT_EQ(c.client.readLine(), text);
}

TEST(TcpClientTest, ServerHangsUp) {
    Connection c;
    ::shutdown(c.server.fd.get(), SHUT_RDWR);
    EXPECT_EQ(c.client.readLine(), std::nullopt);
}

// ---------- Trader ----------

// The answer FILLED must not be mistaken for a FILL notice
TEST(TraderTest, SkipsFillButNotFilled) {
    Connection c;
    c.server.say("WELCOME client=0\n");
    Trader trader{std::move(c.client), "buy"};
    auto server = std::async(std::launch::async, [&] {
        const auto line = c.server.hear();
        c.server.say("FILL id=1 qty=1 price=100 remaining=0\nFILLED id=2 qty=3 avg=100.00\n");
        ::shutdown(c.server.fd.get(), SHUT_WR); // so that a wrong answer can't block the test
        return line;
    });
    std::mt19937 rng{1};
    EXPECT_TRUE(trader.take(rng, 105)) << "FILLED was skipped";
    const auto line = server.get();
    EXPECT_TRUE(line.starts_with("buy ")) << line;
    EXPECT_TRUE(line.ends_with(" 105 ioc")) << line;
}

// More than 10 waiting orders: the oldest are cancelled, by the ids from their own ACK
TEST(TraderTest, CancelsItsOldestOrders) {
    Connection c;
    c.server.say("WELCOME client=0\n");
    Trader trader{std::move(c.client), "sell"};
    auto server = std::async(std::launch::async, [&] {
        std::vector<std::string> cancels;
        int id = 100;
        for (auto line = c.server.hear(); !line.empty(); line = c.server.hear()) {
            if (line.starts_with("cancel ")) {
                cancels.push_back(line);
                c.server.say("CANCELLED id=" + line.substr(7) + " qty=1\n");
            } else c.server.say("ACK id=" + std::to_string(id++) + " side=SELL qty=1 price=1001\n");
        }
        return cancels;
    });
    std::mt19937 rng{1};
    for (int i = 0; i < 13; ++i) ASSERT_TRUE(trader.place(rng, 1001, 1005));
    { Trader gone = std::move(trader); } // hangs up
    EXPECT_EQ(server.get(), (std::vector<std::string>{"cancel 100", "cancel 101", "cancel 102"}));
}

TEST(TraderTest, ServerHangsUp) {
    Connection c;
    c.server.say("WELCOME client=0\n");
    Trader trader{std::move(c.client), "buy"};
    ::shutdown(c.server.fd.get(), SHUT_RDWR);
    std::mt19937 rng{1};
    EXPECT_FALSE(trader.place(rng, 995, 999));
    EXPECT_FALSE(trader.take(rng, 1005));
}

// ---------- the whole bot against the real server ----------

TEST(BotTest, KeepsTheMarketHealthy) {
    OrderBook book;
    Sessions sessions;
    const auto port = freePort();
    TcpListener listener{port};
    BlockingQueue<Work> queue;
    std::jthread engine{run, std::ref(queue), std::ref(book), std::ref(sessions)};
    std::vector<std::jthread> threads;
    struct Stop { // also when a test fails halfway
        ~Stop() { sessions.shutdownAll(); threads.clear(); queue.close(); }
        Sessions& sessions;
        std::vector<std::jthread>& threads;
        BlockingQueue<Work>& queue;
    } stop{sessions, threads, queue};
    const auto connect = [&](ClientId id) {
        TcpClient client{"127.0.0.1", port};
        threads.emplace_back(handleClient, id, *listener.accept(2s), std::ref(queue), std::ref(sessions));
        return client;
    };
    {
        Trader buyer{connect(0), "buy"};
        Trader seller{connect(1), "sell"};
        State state{};
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 300; ++i) {
            ASSERT_TRUE(tick(buyer, seller, state));
            const auto [asks, bids] = book.depth();
            if (!asks.empty() && !bids.empty())
                ASSERT_GT(asks.back().price, bids.front().price) << "tick " << i;
            ASSERT_LE(book.getOrdersOf(0).size(), 10u) << "tick " << i;
            ASSERT_LE(book.getOrdersOf(1).size(), 10u) << "tick " << i;
        }
        // 300 ticks take well under a second. Several seconds mean that small messages wait for 40 ms each.
        EXPECT_LT(std::chrono::steady_clock::now() - start, 3s) << "is TCP_NODELAY set in TcpListener::accept?";
    }
    sessions.shutdownAll();
    threads.clear();
    queue.close();
    engine.join();
    EXPECT_GT(book.trades().size(), 50u);
}

// ---------- the trade tape has a limit ----------

TEST(TradeLimit, KeepsOnlyTheLatest) {
    constexpr int limit = 10'000, extra = 5;
    OrderBook book;
    Order big{1, Side::SELL, limit + extra, 100};
    book.add(big);
    for (int i = 0; i < limit + extra; ++i) {
        Order one{2, Side::BUY, 1, 100};
        book.add(one);
    }
    const auto trades = book.trades();
    ASSERT_EQ(trades.size(), static_cast<std::size_t>(limit));
    EXPECT_EQ(trades.front().buyId, extra + 1); // id 0 is the big order, so buy number 6 has id 6
    EXPECT_EQ(trades.back().buyId, limit + extra);
}
