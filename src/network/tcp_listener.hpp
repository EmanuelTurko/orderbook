#pragma once

#include <string>
#include <netdb.h>
#include <sys/socket.h>
#include <cstring>
#include <cerrno>
#include <stdexcept>
#include <poll.h>
#include <netinet/tcp.h>

#include "file_descriptor.hpp"
#include "addr_info.hpp"

class TcpListener {
public:
    TcpListener() = delete;

    explicit TcpListener(const std::string &port) {
        struct addrinfo hints{};
        hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP
        hints.ai_flags = AI_PASSIVE; // Fill in the IP for me

        AddrInfo info{port, hints};
        int yes{1};

        _sock = FileDescriptor(socket(info->ai_family, info->ai_socktype, info->ai_protocol));
        if (_sock.get() < 0)
            throw std::runtime_error(SOCKET + std::string(strerror(errno)));
        if (setsockopt(_sock.get(),SOL_SOCKET,SO_REUSEADDR, &yes, sizeof yes) < 0)
            throw std::runtime_error(SETSOCKOPT + std::string(strerror(errno)));
        if (bind(_sock.get(), info->ai_addr, info->ai_addrlen) < 0)
            throw std::runtime_error(BIND + std::string(strerror(errno)));
        if (listen(_sock.get(), 10) != 0)
            throw std::runtime_error(LISTEN + std::string(strerror(errno)));
    }

    auto accept(std::chrono::milliseconds timeout) -> std::optional<FileDescriptor> {
        if (!waitReadable(timeout)) return std::nullopt;

        FileDescriptor client{::accept(_sock.get(), nullptr, nullptr)};
        if (client.get() < 0) {
            perror(ACCEPT);
            return std::nullopt;
        }
        int yes{1};
        timeval limit{.tv_sec = 0,.tv_usec = 200'000}; // give send a limit of 200ms (how long it can wait)
        setsockopt(client.get(),IPPROTO_TCP,TCP_NODELAY, &yes,sizeof yes);
        setsockopt(client.get(),SOL_SOCKET,SO_SNDTIMEO,&limit,sizeof limit);
        return client;
    }

    auto waitReadable(std::chrono::milliseconds timeout) -> bool {
        pollfd pfd{_sock.get(),POLLIN, 0};
        return poll(&pfd, 1, static_cast<int>(timeout.count())) > 0;
    }

private:
    FileDescriptor _sock{-1};

    static constexpr auto SOCKET = "socket: ";
    static constexpr auto SETSOCKOPT = "setsockopt: ";
    static constexpr auto BIND = "bind: ";
    static constexpr auto LISTEN = "listen: ";
    static constexpr auto ACCEPT = "accept";
};
