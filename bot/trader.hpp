#pragma once
#include <sys/socket.h>
#include <netdb.h>
#include <stdexcept>
#include <cstring>
#include <deque>

#include "network/addr_info.hpp"
#include "server/session.hpp"
#include "network/tcp_client.hpp"


struct State {
    Price middle = 1000;
    std::mt19937 rng;
};

class Trader {
public:
    Trader(TcpClient client,std::string side);
    auto readReply() -> std::optional<std::string>;
    auto place(std::mt19937& rng,Price min,Price max) -> bool;
    auto take(std::mt19937& rng,Price price) -> bool;

    static constexpr auto BUY = "buy";
    static constexpr auto SELL = "sell";
private:
    auto ask(const std::string& line) -> std::optional<std::string>;
    TcpClient _client;
    std::string _side;
    std::deque<Id> _live;

    static constexpr auto FILL = "FILL ";
    static constexpr auto CANCEL = "cancel";
    static constexpr auto ACK = "ACK";
    static constexpr auto PARTIAL = "PARTIAL";
    static constexpr auto IOC = "ioc";

};
auto parseId(std::string_view line) -> std::optional<Id>;
auto tick(Trader& buyer,Trader& seller, State &state) -> bool;
