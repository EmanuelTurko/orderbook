#pragma once

#include <string>
#include <netdb.h>
#include <sys/socket.h>
#include <cstring>
#include <cerrno>
#include <stdexcept>

#include "file_descriptor.hpp"
#include "addr_info.hpp"

class TcpListener {
public:
    TcpListener() = delete;
    explicit TcpListener(const std::string& port) {

        struct addrinfo hints{};
        hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP
        hints.ai_flags = AI_PASSIVE; // Fill in the IP for me

        AddrInfo info{port,hints};
        int yes{1};

        assert(&info);
        _sock = FileDescriptor(socket(info->ai_family,info->ai_socktype,info->ai_protocol));
        if (_sock.get() <0)
            throw std::runtime_error("socket: " + std::string(strerror(errno)));
        if (setsockopt(_sock.get(),SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes) < 0)
            throw std::runtime_error("setsockopt: " + std::string(strerror(errno)));
        if (bind(_sock.get(),info->ai_addr,info->ai_addrlen) < 0)
            throw std::runtime_error("bind: " + std::string(strerror(errno)));
        if (listen(_sock.get(),10) != 0)
            throw std::runtime_error("listen: " + std::string(strerror(errno)));
    }
    auto accept() -> FileDescriptor {
        sockaddr_storage storage{};
        socklen_t size = sizeof storage;

        return FileDescriptor(::accept(_sock.get(),reinterpret_cast<sockaddr*>(&storage),&size));
    }

private:
    FileDescriptor _sock{-1};
};