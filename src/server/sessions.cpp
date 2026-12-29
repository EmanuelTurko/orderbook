#include "sessions.hpp"

auto Sessions::add(ClientId id, FileDescriptor &fd) -> void {
    std::scoped_lock lock(_mtx);

    auto client = std::make_shared<Client>();
    client->fd = &fd;
    _clients.emplace(id,client);
}

auto Sessions::remove(const ClientId id) -> void {
    std::shared_ptr<Client> client{};
    {
        std::scoped_lock lock(_mtx);
        auto it = _clients.find(id);
        if (it == _clients.end()) return;

        client = std::move(it->second);
        _clients.erase(id);
    }
    std::scoped_lock lock(client->mtx);
    client->fd = nullptr;
}