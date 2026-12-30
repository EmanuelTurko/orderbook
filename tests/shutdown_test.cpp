#include <chrono>
#include <future>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <vector>

#include <gtest/gtest.h>
#include "../src/engine/engine.hpp"
#include "../src/network/tcp_listener.hpp"
#include "../src/server/session.hpp"
#include "../src/server/sessions.hpp"

using namespace std::chrono_literals;
namespace {
    // Two connected sockets without a network: ours is the end the server uses.
    struct Pair {
        Pair() : Pair(make()) {}
        FileDescriptor ours;
        FileDescriptor theirs;

    private:
        struct Raw { int fds[2]{-1, -1}; };
        explicit Pair(Raw r) : ours(r.fds[0]), theirs(r.fds[1]) {}
        static auto make() -> Raw {
            Raw r;
            EXPECT_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, r.fds), 0);
            return r;
        }
    };

    auto readOnce(const FileDescriptor& fd) -> ssize_t {
        char buf[64];
        return ::recv(fd.get(), buf, sizeof buf, 0);
    }

    // True if the thread finished in time. If not, the other end hangs up, so that the test can end.
    template<typename T>
    auto finished(std::future<T>& f, const Pair& p) -> bool {
        if (f.wait_for(3s) == std::future_status::ready) return true;
        ::shutdown(p.theirs.get(), SHUT_RDWR);
        return false;
    }

    // Asks Linux for a port that is free right now.
    auto freePort() -> int {
        FileDescriptor s{socket(AF_INET, SOCK_STREAM, 0)};
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        socklen_t size = sizeof addr;
        EXPECT_EQ(bind(s.get(), reinterpret_cast<sockaddr*>(&addr), size), 0);
        EXPECT_EQ(getsockname(s.get(), reinterpret_cast<sockaddr*>(&addr), &size), 0);
        return ntohs(addr.sin_port);
    }

    auto connectTo(int port) -> FileDescriptor {
        FileDescriptor s{socket(AF_INET, SOCK_STREAM, 0)};
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port));
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        EXPECT_EQ(::connect(s.get(), reinterpret_cast<sockaddr*>(&addr), sizeof addr), 0);
        return s;
    }
}

// ---------- TcpListener::accept with a timeout ----------

TEST(Listener, GivesUpWhenNobodyComes) {
    TcpListener listener{std::to_string(freePort())};
    const auto start = std::chrono::steady_clock::now();
    EXPECT_FALSE(listener.accept(50ms).has_value());
    const auto took = std::chrono::steady_clock::now() - start;
    EXPECT_GE(took, 45ms);
    EXPECT_LT(took, 2s);
}

TEST(Listener, ReturnsTheClient) {
    const auto port = freePort();
    TcpListener listener{std::to_string(port)};
    const auto client = connectTo(port);

    auto accepted = listener.accept(2s);
    ASSERT_TRUE(accepted.has_value());
    ASSERT_EQ(::send(client.get(), "hi", 2, 0), 2);
    EXPECT_EQ(readOnce(*accepted), 2);
}

TEST(Listener, PortInUseThrows) {
    const auto port = std::to_string(freePort());
    TcpListener first{port};
    EXPECT_THROW(TcpListener{port}, std::runtime_error);
}

// ---------- Sessions::shutdownAll ----------

TEST(ShutdownAll, WakesAClientThatWaitsInRecv) {
    Sessions sessions;
    Pair p;
    sessions.add(1, p.ours);
    auto reader = std::async(std::launch::async, [&] { return readOnce(p.ours); });
    std::this_thread::sleep_for(20ms);

    sessions.shutdownAll();
    EXPECT_TRUE(finished(reader, p)) << "the client thread still sleeps in recv";
    EXPECT_EQ(reader.get(), 0);
}

TEST(ShutdownAll, WithoutClients) {
    Sessions sessions;
    sessions.shutdownAll();
}

// The client connects in the last moment, when shutdownAll is already through
TEST(ShutdownAll, ClientWhoComesTooLate) {
    Sessions sessions;
    sessions.shutdownAll();
    Pair p;
    sessions.add(1, p.ours);
    auto reader = std::async(std::launch::async, [&] { return readOnce(p.ours); });
    EXPECT_TRUE(finished(reader, p)) << "add has to look at _closing";
    EXPECT_EQ(reader.get(), 0);
}

// The client never reads, so send gets stuck. shutdownAll must neither wait for it nor leave it there.
TEST(ShutdownAll, FreesAStuckSend) {
    Sessions sessions;
    Pair p;
    sessions.add(1, p.ours);
    auto sender = std::async(std::launch::async, [&] { return sessions.send(1, std::string(8'000'000, 'x')); });
    std::this_thread::sleep_for(50ms);

    auto closer = std::async(std::launch::async, [&] { sessions.shutdownAll(); });
    EXPECT_TRUE(finished(closer, p)) << "shutdownAll waits for a slow client";
    EXPECT_TRUE(finished(sender, p)) << "send is still stuck";
    EXPECT_FALSE(sender.get());
}

// The same steps as main: threads with handleClient, then shutdownAll, then all of them end
TEST(ShutdownAll, EveryClientThreadEnds) {
    BlockingQueue<Work> queue;
    Sessions sessions;
    std::vector<Pair> pairs(8);
    std::vector<std::future<void>> threads;
    for (std::size_t i = 0; i < pairs.size(); ++i)
        threads.push_back(std::async(std::launch::async, [&, i] {
            handleClient(static_cast<ClientId>(i), std::move(pairs[i].ours), queue, sessions);
        }));
    for (std::size_t i = 0; i < 4; ++i) readOnce(pairs[i].theirs); // some already have their WELCOME, some may not

    sessions.shutdownAll();
    for (std::size_t i = 0; i < threads.size(); ++i)
        EXPECT_TRUE(finished(threads[i], pairs[i])) << "client " << i << " never ended";
}
