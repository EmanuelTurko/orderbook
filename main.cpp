#include <iostream>

#include <stdio.h>
#include <string.h>
#include "order_book.hpp"
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>

int main(int argc, char *argv[]) {

    struct addrinfo req{}, *res{};
    int sock{};

    req.ai_family = AF_INET;
    req.ai_socktype = SOCK_STREAM;
    req.ai_flags = AI_PASSIVE;

    if (const auto info = getaddrinfo(nullptr,"1234", &req,&res); info != 0) {
        std::cout << "getaddrinfo: " << gai_strerror(info) << "\n";
        return EXIT_FAILURE;
    }
    if (sock = socket(res->ai_family,res->ai_socktype,res->ai_protocol); sock <0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (bind(sock,res->ai_addr,res->ai_addrlen) < 0) {
        perror("bind");
        return EXIT_FAILURE;
    }
    if (listen(sock,10) != 0) {
        perror("listen");
        return EXIT_FAILURE;
    }

    std::cout <<"running on port 1234..." << "\n";

    while (true) {
        struct addrinfo client_addr{};
        socklen_t size = sizeof client_addr;
        auto clientfd = accept(sock,reinterpret_cast<sockaddr*>(&client_addr),&size);
        if (clientfd != 0) {
            std::cout << "hello from client\n";
            continue;
        }
    }

}
