#pragma once

#include <string_view>

#include "protocol.hpp"
#include "sessions.hpp"
#include "../book/order_book.hpp"
#include "../network/file_descriptor.hpp"

auto sendAll(FileDescriptor& to, std::string msg)-> bool;
auto recv(FileDescriptor& from,std::string& msg) -> ssize_t;
auto execute(Command& command,FileDescriptor& client,ClientId self,OrderBook& book) -> void;
auto handleClient(ClientId owner,FileDescriptor fd, OrderBook& book,Sessions& sessions) -> void;
auto errorCodeStr(ErrorCode ec) -> std::string;
