#pragma once

#include <cstring>
#include <deque>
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

class TcpClient {
public:
    TcpClient(const std::string &host, const std::string &port) {
        struct addrinfo hints{};
        hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP

        AddrInfo info{port, hints, host};

        _sock = FileDescriptor(socket(info->ai_family, info->ai_socktype, info->ai_protocol));
        if (_sock.get() < 0)
            throw std::runtime_error(SOCKET + std::string(strerror(errno)));
        if (::connect(_sock.get(), info->ai_addr, info->ai_addrlen) != 0)
            throw std::runtime_error(CONNECT + std::string(strerror(errno)));
    }

    auto sendLine(std::string line) -> bool {
        line += '\n';
        return sendAll(_sock, line);
    }

    auto readLine() -> std::optional<std::string> {
        while (true) {
            if (auto line = _lines.nextLine())
                return *line;
            std::string buf(BUFFER_SIZE, '\0');
            auto bytes = recv(_sock, buf);
            if (bytes <= 0) return std::nullopt;
            _lines.append({buf.data(), static_cast<size_t>(bytes)});
        }
    }

private:
    FileDescriptor _sock{-1};
    LineBuffer _lines{};

};

struct State {
    Price middle = 1000;
    std::deque<Id> buys;
    std::deque<Id> sells;
    std::mt19937 rng;
};
class Trader {
public:
    Trader(const std::string& host,const std::string& port,std::string side);
    auto place(std::mt19937& rng,Price min,Price max) -> bool;
    auto take(std::mt19937& rng,Price price) -> bool;
private:
    auto ask(const std::string& line) -> std::optional<std::string>;
    TcpClient _client;
    std::string _side;
    std::deque<Id> _live;

    static constexpr std::size_t BUFFER_SIZE = 64;
    static constexpr auto SOCKET = "socket: ";
    static constexpr auto CONNECT = "connect: ";
    static constexpr auto ID = "id=";
    static constexpr auto FILL = "FILL";
    static constexpr auto BUY = "buy";
    static constexpr auto SELL = "sell";
    static constexpr auto CANCEL = "cancel";
    static constexpr auto ACK = "ACK";
    static constexpr auto PARTIAL = "PARTIAL";
    static constexpr auto IOC = "ioc";
};
inline auto readReply(TcpClient &client) -> std::optional<std::string> {
    while (const auto line = client.readLine()) {
        if (!line) break;
        if (line->starts_with(TcpClient::FILL))
            continue;
        return *line;
    }
    return std::nullopt;
}


inline auto parseId(const std::string_view line) -> std::optional<Id> {
    const auto pos = line.find(ID);
    if (pos == std::string_view::npos) return std::nullopt;

    const auto sv = line.substr(pos + 3);
    Id id{};
    const auto [ptr,ec] = std::from_chars(sv.data(), sv.data() + sv.size(), id);
    if (ec != std::errc{}) return std::nullopt;
    return id;
}

inline auto ask(TcpClient &client, const std::string &line) -> std::optional<std::string> {
    if (!client.sendLine(line)) return std::nullopt;
    return readReply(client);
}

inline auto place(TcpClient &maker, std::mt19937 &rng, std::deque<Id> &live, const std::string &side, const int min,
                  const int max) -> bool {
    std::uniform_int_distribution<Price> price(min, max);
    std::uniform_int_distribution<Quantity> qty(1, 30);
    const auto reply = ask(maker, std::format("{} {} {}", side, qty(rng), price(rng)));
    if (!reply || reply->empty()) return false;

    if (reply->starts_with(ACK) || reply->starts_with(PARTIAL)) {
        if (auto id = parseId(*reply))
            live.emplace_back(*id);
    }
    while (live.size() > 10) {
        auto id = live.front();
        live.pop_front();

        if (!ask(maker, std::format("{} {}", CANCEL, id))) return false;
    }
    return true;
}

inline auto tick(TcpClient &buyer, TcpClient &seller, State &state) -> bool {
    std::uniform_int_distribution<int> step(-1, 1);
    std::bernoulli_distribution coin(0.5);
    state.middle += step(state.rng);

    if (!place(buyer, state.rng, state.buys, BUY, state.middle - 5, state.middle - 1)) return false;
    if (!place(seller, state.rng, state.sells, SELL, state.middle + 1, state.middle + 5)) return false;


    if (step(state.rng) == 0) {
        std::uniform_int_distribution<Quantity> qty(1, 30);
        if (coin(state.rng)) {
            if (!ask(buyer, std::format("{} {} {} {}", BUY, qty(state.rng), state.middle + 5,IOC))) return false;
        } else {
            if (!ask(seller, std::format("{} {} {} {}", SELL, qty(state.rng), state.middle - 5,IOC))) return false;
        }
    }
    return true;
}
