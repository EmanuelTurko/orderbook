


#include <stdlib.h>
#include <thread>

#include "tcp_client.hpp"

int main(int argc, char* argv[]) {
    if (argc != 3)
        return EXIT_FAILURE;
    auto host = argv[1];
    auto port = argv[2];

        TcpClient client(host,port);
}
