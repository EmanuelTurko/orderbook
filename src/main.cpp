
#include <iostream>
#include <ranges>
#include <thread>

#include "session.hpp"
#include "tcp_listener.hpp"



int main(int argc, char *argv[]) {
    Order order2{BUY,5,500};
    OrderBook ob{};
    ob.add(order2);

    try {
        TcpListener listener{"1234"};
        std::cout <<"running on port 1234...hehe" << "\n";
        while (true) {
            auto cfd = listener.accept();
            if (cfd.get() < 0) {
                perror("accept");
                continue;
            }
            std::thread t(handleClient,std::move(cfd),std::ref(ob));
            t.detach();
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;

}
