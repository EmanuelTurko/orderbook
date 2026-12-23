#pragma once

#include <string_view>

#include "protocol.hpp"
#include "line_buffer.hpp"
#include "order_book.hpp"
#include "file_descriptor.hpp"

auto sendAll(FileDescriptor& to, std::string msg,bool endReply=false)-> bool;
auto recv(FileDescriptor& from,std::string& msg) -> ssize_t;
auto execute(Command& command,FileDescriptor& client,ClientId self,OrderBook& book) -> void;
auto handleClient(FileDescriptor client,ClientId owner, OrderBook& book) -> void;
auto errorCodeStr(ErrorCode ec) -> std::string;
