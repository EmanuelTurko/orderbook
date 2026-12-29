#include "sessions.hpp"

#include "session.hpp"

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

        client = std::move(it->second); // Safe to move since we delete it after
        _clients.erase(id);
    }
    std::scoped_lock lock(client->mtx);
    client->fd = nullptr;
}

auto Sessions::send(const ClientId id,const std::string& msg) -> bool {
    std::shared_ptr<Client> client{};
    {
        std::scoped_lock lock(_mtx);
        auto it = _clients.find(id);
        if (it == _clients.end()) return false;

        client = it->second; // Unsafe to move since we would empty slot in _clients
    }
    std::scoped_lock lock(client->mtx);
    if (!client->fd) return false;

    return sendAll(*client->fd,msg);
}

SessionGuard::SessionGuard(Sessions &sessions, ClientId id, FileDescriptor &fd)
:_sessions(sessions),
    _id(id){
    sessions.add(id,fd);
}

SessionGuard::~SessionGuard() {
    _sessions.remove(_id);
}
