#pragma once

#include <string>
#include <mutex>
#include <unordered_map>
#include <memory>

#include "network/file_descriptor.hpp"
#include "book/common.hpp"

class Sessions {
public:
    auto add(ClientId id, FileDescriptor& fd) -> void;
    auto remove(ClientId id) -> void;
    auto send(ClientId id,const std::string& msg) -> bool; // false = not connected
    auto shutdownAll() -> void;

private:
    struct Client{FileDescriptor* fd; std::mutex mtx;};
    std:: mutex _mtx;
    std::unordered_map<ClientId,std::shared_ptr<Client>> _clients;
    bool _closing{};


};
class SessionGuard {
public:

    SessionGuard(Sessions& sessions,ClientId id,FileDescriptor& fd);
    ~SessionGuard();

    SessionGuard(SessionGuard&) = delete;
    SessionGuard& operator=(const SessionGuard&) = delete;

private:
    Sessions& _sessions;
    ClientId _id;
};