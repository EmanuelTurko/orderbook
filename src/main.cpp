
#include <iostream>
#include <ranges>
#include <thread>
#include <csignal>

#include "engine/blocking_queue.hpp"
#include "server/session.hpp"
#include "server/sessions.hpp"
#include "network/tcp_listener.hpp"

std::atomic stopRequested{false};
using std::chrono_literals::operator ""ms;
void onSignal(int) {
    stopRequested = true;
}
void initSignals(const std::vector<int> &sigs) {
    struct sigaction sa{};
    sa.sa_handler = onSignal;
    for (const auto& sig : sigs)
        sigaction(sig,&sa,nullptr);
}
int main(int argc, char *argv[]) {
    initSignals({SIGINT,SIGTERM});
    auto exitCode = EXIT_SUCCESS;
    OrderBook ob{};
    Sessions s{};
    BlockingQueue<Work> queue;
    std::jthread j{run,std::ref(queue),std::ref(ob),std::ref(s)};
    std::vector<std::jthread> threads{}; // std::jthreads join in its destructor
    std::string port = argc > 1 ? argv[1] : "1234";
    auto shutdown = [&] {s.shutdownAll(); threads.clear(); queue.close();};

    try {
        ClientId nextClient{};
        TcpListener listener{port};
        std::cout <<std::format("running on port {}...\n",port);

        while (!stopRequested) {
            if (auto client = listener.accept(200ms))
                threads.emplace_back(handleClient,nextClient++,std::move(*client),std::ref(ob),std::ref(s));
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        shutdown();
        return EXIT_FAILURE;
    }
    shutdown();
    return EXIT_SUCCESS;
}
