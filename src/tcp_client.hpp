#pragma once

#include <cstring>
#include <iostream>
#include <string>
#include <optional>
#include <sys/socket.h>
#include <netdb.h>
#include <stdexcept>

#include "network/addr_info.hpp"
#include "network/file_descriptor.hpp"
#include "network/line_buffer.hpp"
#include "server/session.hpp"
constexpr std::size_t BUFFER_SIZE = 64;
class TcpClient {
public:
    TcpClient(const std::string& host,const std::string& port) {
        struct addrinfo hints{};
        hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP

        AddrInfo info{port,hints,host};

            _sock = FileDescriptor(socket(info->ai_family,info->ai_socktype,info->ai_protocol));
            if (_sock.get() < 0)
                throw std::runtime_error("socket: " + std::string(strerror(errno)));
            if (::connect(_sock.get(),info->ai_addr,info->ai_addrlen) != 0)
                throw std::runtime_error("connect: " + std::string(strerror(errno)));
    }
    auto sendLine(std::string line) -> bool {
        line += '\n';
        return sendAll(_sock,line);
    }
    auto readLine() -> std::optional<std::string> {
        while (true) {
            if (auto line = _lines.nextLine())
                return *line;
            std::string buf(BUFFER_SIZE,'\0');
            auto bytes = recv(_sock,buf);
            if (bytes <= 0) return std::nullopt;
            _lines.append({buf.data(),static_cast<size_t>(bytes)});
        }
    }
private:
    FileDescriptor _sock{-1};
    LineBuffer _lines{};
};
