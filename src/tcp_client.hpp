#pragma once

#include <cstring>
#include <deque>
#include <iostream>
#include <string>
#include <optional>
#include <sys/socket.h>
#include <netdb.h>
#include <random>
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
struct State{Price middle = 1000; std::deque<Id> live; std::mt19937 rng;};

auto readReply(TcpClient& client) -> std::optional<std::string>;

inline auto parseId(const std::string_view line) -> std::optional<Id> {
    const auto pos = line.find("id=");
    if (pos == std::string_view::npos) return std::nullopt;

    const auto sv = line.substr(pos+3);
    Id id{};
    const auto [ptr,ec] = std::from_chars(sv.data(),sv.data()+sv.size(),id);
    if (ec!= std::errc{}) return std::nullopt;
    return id;
}

inline auto place(TcpClient& maker,State& state, std::string_view side, const int min, const int max) -> bool {
    std::uniform_int_distribution<Price> price(min,max);
    std::uniform_int_distribution<Quantity> qty(1,30);
    return maker.sendLine(std::format("{} {} {}",side,qty(state.rng),price(state.rng)));
}
inline auto tick(TcpClient& maker, TcpClient& taker, State& state) -> bool {
    std::uniform_int_distribution<int> step(-1,1);
    state.middle += step(state.rng);
    if (!place(maker,state,"buy",state.middle-5,state.middle-1)) return false;
    if (!place(maker,state,"sell",state.middle+1,state.middle+5)) return false;

    {
        auto reply = readReply(maker);
        if (!reply || reply->empty()) return false;
        if (reply->starts_with("ACK") || reply->starts_with("PARTIAL")) {
            auto id = parseId(*reply);
            if (id)
                state.live.emplace_back(*id);
        }
    }
    {
        if (state.live.size() > 20) {
            auto id = state.live.front();
            state.live.pop_front();
            maker.sendLine(std::format("cancel {}",id));
            auto reply = readReply(maker);
            if (!reply || reply->empty()) return false;
        }
    }

    return true;
}