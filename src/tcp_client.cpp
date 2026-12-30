#include "tcp_client.hpp"
static constexpr auto ID = "id=";
TcpClient::TcpClient(const std::string &host, const std::string &port) {
    struct addrinfo hints{};
    hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
    hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP

    const AddrInfo info{port, hints, host};

    _sock = FileDescriptor(socket(info->ai_family, info->ai_socktype, info->ai_protocol));
    if (_sock.get() < 0)
        throw std::runtime_error(SOCKET + std::string(strerror(errno)));
    if (::connect(_sock.get(), info->ai_addr, info->ai_addrlen) != 0)
        throw std::runtime_error(CONNECT + std::string(strerror(errno)));
}

auto TcpClient::sendLine(std::string line) -> bool {
    line += '\n';
    return sendAll(_sock, line);
}

auto TcpClient::readLine() -> std::optional<std::string> {
    while (true) {
        if (auto line = _lines.nextLine())
            return *line;

        std::string buf(BUFFER_SIZE, '\0');
        const auto bytes = recv(_sock, buf);
        if (bytes <= 0) return std::nullopt;
        _lines.append({buf.data(), static_cast<size_t>(bytes)});
    }
}

Trader::Trader(TcpClient client, std::string side)
    : _client(std::move(client)),
      _side(std::move(side)) {
    if (!_client.readLine()) throw std::runtime_error("no WELCOME line");
}

auto Trader::readReply() -> std::optional<std::string> {
    while (const auto line = _client.readLine()) {
        if (!line) break;
        if (line->starts_with(FILL))
            continue;
        return *line;
    }
    return std::nullopt;
}

auto Trader::place(std::mt19937 &rng, const Price min, const Price max) -> bool {
    std::uniform_int_distribution<Price> price(min, max);
    std::uniform_int_distribution<Quantity> qty(1, 30);
    const auto reply = ask(std::format("{} {} {}", _side, qty(rng), price(rng)));
    if (!reply || reply->empty()) return false;

    if (reply->starts_with(ACK) || reply->starts_with(PARTIAL)) {
        if (auto id = parseId(*reply))
            _live.emplace_back(*id);
    }
    while (_live.size() > 10) {
        auto id = _live.front();
        _live.pop_front();

        if (!ask(std::format("{} {}", CANCEL, id))) return false;
    }
    return true;
}

auto Trader::take(std::mt19937 &rng, Price price) -> bool {
    std::uniform_int_distribution<Quantity> qty(1, 30);
    return ask(std::format("{} {} {} {}", _side, qty(rng), price, IOC)).has_value();
}

auto Trader::ask(const std::string &line) -> std::optional<std::string> {
    if (!_client.sendLine(line)) return std::nullopt;
    return readReply();
}

auto parseId(const std::string_view line) -> std::optional<Id> {
    const auto pos = line.find(ID);
    if (pos == std::string_view::npos) return std::nullopt;

    const auto sv = line.substr(pos + 3);
    Id id{};
    const auto [ptr,ec] = std::from_chars(sv.data(), sv.data() + sv.size(), id);
    if (ec != std::errc{}) return std::nullopt;
    return id;
}

auto tick(Trader &buyer, Trader &seller, State &state) -> bool {
    std::uniform_int_distribution<int> step(-1, 1);
    std::bernoulli_distribution coin(0.5);
    state.middle += step(state.rng);

    if (!buyer.place(state.rng,state.middle-5,state.middle-1)) return false;
    if (!seller.place(state.rng,state.middle+1,state.middle+5)) return false;

    if (step(state.rng)!=0) return true;
    return coin(state.rng)? buyer.take(state.rng,state.middle+5):
                                seller.take(state.rng,state.middle-5);
}
