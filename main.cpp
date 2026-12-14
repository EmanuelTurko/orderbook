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
    Order order1{BUY,5,10};
    Order order2{BUY,5,500};
    OrderBook ob{};
    ob.add(order1);
    ob.add(order2);

    struct addrinfo req{},clientAddr{}, *res{};
    socklen_t addrSize = sizeof clientAddr;
    int fd{};

    req.ai_family = AF_INET;
    req.ai_socktype = SOCK_STREAM;
    req.ai_flags = AI_PASSIVE;

    if (const auto info = getaddrinfo(nullptr,"1234", &req,&res); info != 0) {
        std::cout << "getaddrinfo: " << gai_strerror(info) << "\n";
        return EXIT_FAILURE;
    }
    if (fd = socket(res->ai_family,res->ai_socktype,res->ai_protocol); fd <0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (bind(fd,res->ai_addr,res->ai_addrlen) < 0) {
        perror("bind");
        return EXIT_FAILURE;
    }
    if (listen(fd,10) != 0) {
        perror("listen");
        return EXIT_FAILURE;
    }

    std::cout <<"running on port 1234..." << "\n";

    while (true) {
        auto cfd = accept(fd,reinterpret_cast<sockaddr*>(&clientAddr),&addrSize);
        if (cfd < 0) {
            perror("accept");
            continue;
        }
        for (const auto& [id,order] : ob.get()) {
            auto str = order.print().rdbuf()->str();
            send(cfd,str.c_str(),str.size(),0);
        }
        while (true) {
            char buf[100];
            ssize_t bytes;
            if (bytes = (recv(cfd,buf,100-1,0)); bytes < 0) {
                perror("recv");
                return EXIT_FAILURE;
            }
            if (bytes == 0) {
                close(cfd);
                break;
            }
            buf[bytes-1] = '\0';
            printf("host: received '%s'\n",buf);
        }

    }

    return 0;

}
