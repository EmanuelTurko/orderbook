#include <atomic>
#include <fcntl.h>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include "../src/server/protocol.hpp"
#include "../src/server/session.hpp"
#include "../src/server/sessions.hpp"

namespace {
    // A connected client without a network: `server` is the end our code writes to, `client` is the
    // other end. SOCK_SEQPACKET keeps messages apart, so one read() returns exactly one send().
    struct TestClient {
        explicit TestClient(int type = SOCK_SEQPACKET) : TestClient(makePair(type)) {}

        auto read() const -> std::string {
            std::string buf(4096, '\0');
            const auto n = ::recv(client.get(), buf.data(), buf.size(), MSG_DONTWAIT);
            return n > 0 ? buf.substr(0, static_cast<std::size_t>(n)) : "nothing";
        }

        FileDescriptor server;
        FileDescriptor client;

    private:
        struct Pair { int fds[2]{-1, -1}; };
        explicit TestClient(Pair p) : server(p.fds[0]), client(p.fds[1]) {}
        static auto makePair(int type) -> Pair {
            Pair p;
            EXPECT_EQ(socketpair(AF_UNIX, type, 0, p.fds), 0);
            return p;
        }
    };

    auto run(OrderBook& book, Sessions& sessions, ClientId owner, std::string_view line) -> void {
        auto command = parseCommand(owner, line);
        ASSERT_TRUE(command.has_value()) << line;
        execute(*command, owner, sessions, book);
    }
}

// ---------- Sessions ----------

TEST(Sessions, SendReachesTheRightClient) {
    Sessions sessions;
    TestClient a, b;
    sessions.add(1, a.server);
    sessions.add(2, b.server);
    EXPECT_TRUE(sessions.send(2, "hello\n"));
    EXPECT_EQ(b.read(), "hello\n");
    EXPECT_EQ(a.read(), "nothing");
}

TEST(Sessions, SendWorksMoreThanOnce) {
    Sessions sessions;
    TestClient a;
    sessions.add(1, a.server);
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(sessions.send(1, std::format("line {}\n", i)));
        EXPECT_EQ(a.read(), std::format("line {}\n", i));
    }
}

TEST(Sessions, UnknownClient) {
    Sessions sessions;
    EXPECT_FALSE(sessions.send(7, "hello\n"));
    sessions.remove(7); // nothing to remove, must not crash
}

TEST(Sessions, NothingIsSentAfterRemove) {
    Sessions sessions;
    TestClient a;
    sessions.add(1, a.server);
    sessions.remove(1);
    EXPECT_FALSE(sessions.send(1, "hello\n"));
    EXPECT_EQ(a.read(), "nothing");
}

TEST(SessionGuard, AddsAndRemoves) {
    Sessions sessions;
    TestClient a;
    {
        SessionGuard guard(sessions, 1, a.server);
        EXPECT_TRUE(sessions.send(1, "hello\n"));
    }
    EXPECT_FALSE(sessions.send(1, "too late\n"));
}

// ---------- FILL goes to the waiting side ----------

TEST(FillPush, WaitingClientHearsAboutTheTrade) {
    OrderBook book;
    Sessions sessions;
    TestClient a, b;
    SessionGuard ga(sessions, 1, a.server), gb(sessions, 2, b.server);

    run(book, sessions, 1, "sell 5 100");
    EXPECT_EQ(a.read(), "ACK id=0 side=SELL qty=5 price=100\n");

    run(book, sessions, 2, "buy 3 100");
    EXPECT_EQ(a.read(), "FILL id=0 qty=3 price=100 remaining=2\n");
    EXPECT_EQ(b.read(), "FILLED id=1 qty=3 avg=100.00\n");
    EXPECT_EQ(b.read(), "nothing"); // no FILL for the side that sent the order
}

TEST(FillPush, OneLinePerWaitingOrder) {
    OrderBook book;
    Sessions sessions;
    TestClient a, b, c;
    SessionGuard ga(sessions, 1, a.server), gb(sessions, 2, b.server), gc(sessions, 3, c.server);
    run(book, sessions, 1, "sell 3 100");
    run(book, sessions, 2, "sell 6 101");
    a.read();
    b.read();

    run(book, sessions, 3, "buy 5 105");
    EXPECT_EQ(a.read(), "FILL id=0 qty=3 price=100 remaining=0\n");
    EXPECT_EQ(b.read(), "FILL id=1 qty=2 price=101 remaining=4\n");
}

TEST(FillPush, AlsoAfterModify) {
    OrderBook book;
    Sessions sessions;
    TestClient a, b;
    SessionGuard ga(sessions, 1, a.server), gb(sessions, 2, b.server);
    run(book, sessions, 1, "sell 5 105");
    run(book, sessions, 2, "buy 2 100");
    a.read();
    b.read();

    run(book, sessions, 2, "modify 1 2 105");
    EXPECT_EQ(a.read(), "FILL id=0 qty=2 price=105 remaining=3\n");
}

TEST(FillPush, WaitingClientAlreadyLeft) {
    OrderBook book;
    Sessions sessions;
    TestClient a, b;
    SessionGuard gb(sessions, 2, b.server);
    {
        SessionGuard ga(sessions, 1, a.server);
        run(book, sessions, 1, "sell 5 100");
        a.read();
    }
    run(book, sessions, 2, "buy 3 100");
    EXPECT_EQ(b.read(), "FILLED id=1 qty=3 avg=100.00\n");
    EXPECT_EQ(a.read(), "nothing");
}

// ---------- a FILL can never land in the middle of a long reply ----------

TEST(OneMessage, LongRepliesAreSentInOnePiece) {
    OrderBook book;
    Sessions sessions;
    TestClient a, b;
    SessionGuard ga(sessions, 1, a.server), gb(sessions, 2, b.server);
    run(book, sessions, 1, "sell 5 105");
    run(book, sessions, 1, "buy 5 100");
    run(book, sessions, 2, "sell 1 100");
    while (a.read() != "nothing") {}

    for (const auto* command : {"view", "mine", "trades", "history"}) {
        run(book, sessions, 1, command);
        const auto reply = a.read();
        EXPECT_TRUE(reply.ends_with("END\n")) << command << " was sent in several pieces, the first one is: " << reply;
        while (a.read() != "nothing") {}
    }
}

// ---------- clients come and go while others send to them ----------

TEST(SessionsStress, SendWhileClientsLeave) {
    constexpr int clients = 4, rounds = 300;
    Sessions sessions;
    std::atomic<int> running{clients};
    std::vector<std::thread> threads;

    for (ClientId id = 0; id < clients; ++id)
        threads.emplace_back([&, id] {
            for (int i = 0; i < rounds; ++i) {
                TestClient me{SOCK_STREAM};
                fcntl(me.server.get(), F_SETFL, O_NONBLOCK); // a full buffer must not block this test
                SessionGuard guard(sessions, id, me.server);
                sessions.send(id, "WELCOME\n");
                me.read();
            }
            --running;
        });
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&] {
            while (running > 0)
                for (ClientId id = 0; id < clients; ++id) sessions.send(id, "FILL id=1 qty=1 price=1 remaining=0\n");
        });
    for (auto& t : threads) t.join();

    for (ClientId id = 0; id < clients; ++id) EXPECT_FALSE(sessions.send(id, "nobody left\n"));
}
