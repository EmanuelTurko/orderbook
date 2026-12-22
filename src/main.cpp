
#include <iostream>
#include <ranges>
#include <thread>

#include "session.hpp"
#include "tcp_listener.hpp"



int main(int argc, char *argv[]) {
    OrderBook ob{};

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
            std::thread t(handleClient,std::move(cfd),nextClient++,std::ref(ob));
            t.detach();
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;

}
