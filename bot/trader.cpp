#include "trader.hpp"

static constexpr auto ID = "id=";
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
