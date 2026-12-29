#pragma once

#include <string>
#include <netdb.h>
#include <stdexcept>

class AddrInfo {
public:
    AddrInfo() = delete;
    explicit AddrInfo(const std::string& port, const addrinfo& hints,const std::string& host = "") {

        if (auto info = getaddrinfo(host.empty()? nullptr : host.c_str(),port.c_str(),&hints,&_res); info != 0) {
            throw std::runtime_error(std::string("getaddrinfo: ") + gai_strerror(info));
        }
    }
    ~AddrInfo() { freeaddrinfo(_res);};
    auto operator->() const -> const addrinfo* { return _res;}

    AddrInfo(const AddrInfo&) = delete;
    auto operator=(const AddrInfo&) -> AddrInfo& = delete;

private:
    addrinfo* _res{};
};
