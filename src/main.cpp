
#include <iostream>
#include <ranges>
#include <thread>

#include "server/session.hpp"
#include "server/sessions.hpp"
#include "network/tcp_listener.hpp"


int main(int argc, char *argv[]) {
    OrderBook ob{};
    Sessions s{};

    try {
        TcpListener listener{"1234"};
        std::cout <<"running on port 1234...hehe" << "\n";
        ClientId nextClient = 0;
        while (true) {
            auto cfd = listener.accept();
            if (cfd.get() < 0) {
                perror("accept");
                continue;
            }
            std::thread t(handleClient,nextClient++,std::move(cfd),std::ref(ob),std::ref(s));
            t.detach();
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;

}
