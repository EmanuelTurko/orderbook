#include <iostream>
#include <thread>

#include "../src/network/tcp_client.hpp"
#include "trader.hpp"

using std::chrono_literals::operator ""ms;
int main(int argc, char* argv[]) {
    if (argc != 3)
        return EXIT_FAILURE;
    auto host = argv[1];
    auto port = argv[2];

    State state{.rng = std::mt19937{std::random_device{}()}};
    while (true) {
        try {
            Trader buyer{TcpClient{host,port}, Trader::BUY};
            Trader seller{TcpClient{host,port},Trader::SELL};
            while (::tick(buyer,seller,state)) {
                std::this_thread::sleep_for(500ms);
            }
        } catch (const std::exception& e) {
            std::cerr << e.what() << "\n";
        }
        std::this_thread::sleep_for(2000ms);
    }
}
