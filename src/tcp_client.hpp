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
    TcpClient(const std::string &host, const std::string &port);
    auto sendLine(std::string line) -> bool;
    auto readLine() -> std::optional<std::string>;

private:
    FileDescriptor _sock{-1};
    LineBuffer _lines{};
    static constexpr std::size_t BUFFER_SIZE = 64;
    static constexpr auto SOCKET = "socket: ";
    static constexpr auto CONNECT = "connect: ";
};

struct State {
    Price middle = 1000;
    std::deque<Id> buys;
    std::deque<Id> sells;
    std::mt19937 rng;
};
class Trader {
public:
    Trader(TcpClient client,std::string side);
    auto readReply() -> std::optional<std::string>;
    auto place(std::mt19937& rng,Price min,Price max) -> bool;
    auto take(std::mt19937& rng,Price price) -> bool;
private:
    auto ask(const std::string& line) -> std::optional<std::string>;
    TcpClient _client;
    std::string _side;
    std::deque<Id> _live;

    static constexpr auto FILL = "FILL";
    static constexpr auto BUY = "buy";
    static constexpr auto SELL = "sell";
    static constexpr auto CANCEL = "cancel";
    static constexpr auto ACK = "ACK";
    static constexpr auto PARTIAL = "PARTIAL";
    static constexpr auto IOC = "ioc";
};
auto parseId(std::string_view line) -> std::optional<Id>;
inline auto tick(Trader& buyer,Trader& seller, State &state) -> bool;
