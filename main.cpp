#include <iostream>

#include <stdio.h>
#include <string.h>
#include "order_book.hpp"
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdexcept>

class FileDescriptor {
public:
    FileDescriptor() = delete;

    explicit FileDescriptor(int fd) {_fd = fd;}
    ~FileDescriptor() {if (_fd >= 0) close(_fd);}

    FileDescriptor(FileDescriptor&) = delete;
    auto operator=(FileDescriptor&) -> FileDescriptor& = delete;

    FileDescriptor(FileDescriptor&& other)  noexcept {_fd = other._fd; other._fd = -1;}
    auto operator=(FileDescriptor&& other) noexcept -> FileDescriptor& {
        if (this == &other) return *this;
        if (_fd != -1) close(_fd);
        _fd = other._fd;
        other._fd = -1;
        return *this;
    }

    [[nodiscard]] auto get() const -> int {return _fd;}

private:
    int _fd = -1;
};
class TcpListener {
public:
    TcpListener() = delete;
    explicit TcpListener(const std::string& port) {
        struct addrinfo req{}, *res{};
        int yes{1};
        req.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        req.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP
        req.ai_flags = AI_PASSIVE; // Fill in the IP for me

        if (auto info = getaddrinfo(nullptr,port.c_str(),&req,&res); info != 0) {
            throw std::runtime_error(std::string("getaddrinfo: ") + gai_strerror(info));
        }
        _sock = FileDescriptor(socket(res->ai_family,res->ai_socktype,res->ai_protocol));
        if (_sock.get() <0)
            throw std::runtime_error("socket");
        setsockopt(_sock.get(),SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
        if (bind(_sock.get(),res->ai_addr,res->ai_addrlen) < 0)
            throw std::runtime_error("bind");
        if (listen(_sock.get(),10) != 0)
            throw std::runtime_error("listen");
        freeaddrinfo(res);
    }
    auto accept() -> FileDescriptor {
        sockaddr_storage storage{};
        socklen_t size = sizeof storage;
        FileDescriptor fd(::accept(_sock.get(),reinterpret_cast<sockaddr*>(&storage),&size));

        return fd;
    }

private:
    FileDescriptor _sock{-1};
};

int main(int argc, char *argv[]) {
    Order order1{BUY,5,10};
    Order order2{BUY,5,500};
    OrderBook ob{};
    ob.add(order1);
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
            for (const auto& [id,order] : ob.get()) {
                auto str = "id: " + std::to_string(id) + " " + order.print().rdbuf()->str();
                send(cfd.get(),str.c_str(),str.size(),0);
            }
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
/*
    while (true) {
        auto cfd = accept(fd.get(),reinterpret_cast<sockaddr*>(&clientAddr),&addrSize);
        if (cfd < 0) {
            perror("accept");
            continue;
        }
        for (const auto& [id,order] : ob.get()) {
            auto str = "id: " + std::to_string(id) + " " + order.print().rdbuf()->str();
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
            std::vector<std::string> v;
            while (v.size() <2) {
                std::string s{};
                for (const auto c : buf) {
                    if (c == '\0') {
                        v.emplace_back(s);
                        break;
                    }
                    if (!isspace(c)) {
                        s += c;
                    }
                    else {
                        v.emplace_back(s);
                        s.clear();
                    }
                }
            }
            OrderType type;
            int price;
            int quantity;
            if (v[0] == "buy") {
                type = BUY;
            }
            else {
                type = SELL;
            }
            price = std::stoi(v[1]);
            quantity = std::stoi(v[2]);
            Order order{type,price,quantity};
            ob.add(order);
            std::stringstream ss{};
            ss << buf;
            printf("host: received '%s'\n",ss.rdbuf()->str().c_str());
            for (const auto& [id,ord] : ob.get()) {
                auto str = "id: " + std::to_string(id) + " " + ord.print().rdbuf()->str();
                send(cfd,str.c_str(),str.size(),0);
            }
        }

    }
    */
    return 0;

}
