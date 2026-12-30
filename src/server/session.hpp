#pragma once

#include <string_view>

#include "protocol.hpp"
#include "sessions.hpp"
#include "../book/order_book.hpp"
#include "../network/file_descriptor.hpp"
#include "engine/blocking_queue.hpp"

auto sendAll(FileDescriptor& to,const std::string& msg)-> bool;
auto recv(FileDescriptor& from,std::string& msg) -> ssize_t;
auto execute(Command& command,ClientId owner,Sessions& sessions,OrderBook& book) -> void;
auto handleClient(ClientId owner,FileDescriptor fd,BlockingQueue<Work>& queue,Sessions& sessions) -> void;
auto errorCodeStr(ErrorCode ec) -> std::string;
