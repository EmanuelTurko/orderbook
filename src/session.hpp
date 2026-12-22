#pragma once

#include <string_view>

#include "protocol.hpp"
#include "line_buffer.hpp"
#include "order_book.hpp"
#include "file_descriptor.hpp"

auto sendAll(FileDescriptor& to, std::string_view msg)-> bool;
auto recv(FileDescriptor& from,std::string& msg) -> ssize_t;
auto execute(Command& command,FileDescriptor& client,OrderBook& book) -> void;
auto handleClient(FileDescriptor client, OrderBook& book) -> void;