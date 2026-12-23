#include "session.hpp"

#include <ranges>
#include <sys/socket.h>

constexpr std::size_t BUFFER_SIZE =  64;
auto sendAll(FileDescriptor& to, std::string msg,bool endReply)-> bool {
    size_t sent{};
    if (endReply) msg.append("END\n");
    while (sent < msg.size()) {
        auto bytes = ::send(to.get(),msg.data() + sent,msg.size()-sent,MSG_NOSIGNAL);
        if (bytes < 0) return false;
        sent += bytes;
    }
    return true;
}
auto recv(FileDescriptor& from,std::string& msg) -> ssize_t {
    ssize_t bytes;
    if (bytes = ::recv(from.get(),msg.data(),msg.size(),0); bytes < 0) {
        perror("recv");
        return -1;
    }
    return bytes;
}
auto execute(Command& command,FileDescriptor& client,ClientId self,OrderBook& book) -> void {
    struct CommandVisitor {
        FileDescriptor& client;
        ClientId& self;
        OrderBook& book;

        auto operator()(const NewOrder& cmd) const -> void {
            auto o = toOrder(cmd);
            auto id = book.add(o);
            sendAll(client,describeResult(book,id,cmd.qty));
        }

        auto operator()(const View &) const -> void {
            if (auto b = book.get(); !b.empty()) {
                for (const auto& o : b | std::views::values)
                    sendAll(client, formatOrder(o));
                return;
            }
            sendAll(client, "NO ORDERS\n");
        }
        auto operator()(const Trades&) const ->void {
            if (const auto trades = book.trades(); !trades.empty()) {
                for (const auto& t: trades)
                    sendAll(client, formatTrade(t),true);
                return;
            }
            sendAll(client,"NO TRADES\n");
        }
        auto operator()(const Mine&) const -> void {
            if (const auto& orders = book.getOrdersOf(self); !orders.empty()) {
                for (const auto& o : orders) {
                sendAll(client,formatOrder(o),true);
                }
                return;
            }
            sendAll(client,"NO ORDERS\n");
        }
        auto operator()(const Check& cmd) const -> void {
            if (auto order = book.find(cmd.id); order.has_value()) {
                if (order->getOwner() == self) {
                    sendAll(client,formatOrder(*order));
                    return;
                }
                sendAll(client,errorCodeStr(ErrorCode::NOT_OWNER));
                return;
            }
            sendAll(client,errorCodeStr(ErrorCode::NOT_FOUND));

        }

        auto operator()(const Cancel &cmd) const -> void {
            switch (auto result = book.cancel(self, cmd.id); result.status) {
                case RemoveResult::Removed:
                    assert(result.qty);
                    sendAll(client, std::format("CANCELLED id={} qty={}\n",cmd.id,*result.qty));
                    return;
                case RemoveResult::NotOwner:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case RemoveResult::NotFound:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }
        auto operator()(const History&) const -> void {
            if (const auto history = book.getHistoryOf(self); !history.empty()) {
                for (const auto& h : history)
                    sendAll(client,formatHistory(self,h));
            }
            sendAll(client,"",true);
        }

    };

    std::visit(CommandVisitor{client,self,book},command);
}

auto handleClient(FileDescriptor client,const ClientId owner, OrderBook& book) -> void {

    sendAll(client,std::format("WELCOME client={}\n",owner));
    LineBuffer lb{};
    std::string str(BUFFER_SIZE,'\0');
    while (true) {
        auto bytes = recv(client,str);
        if (bytes <= 0) return;
        lb.append({str.data(),static_cast<size_t>(bytes)});
        while (auto line = lb.nextLine()) {
            auto command = parseCommand(owner,*line);
            if (!command.has_value()) {
                sendAll(client,errorCodeStr(ErrorCode::INVALID_COMMAND));
                continue;
            }
            execute(*command, client,owner, book);
        }
    }
}

auto errorCodeStr(ErrorCode ec) -> std::string {
    switch (ec) {
        case ErrorCode::INVALID_COMMAND:
            return "ERR INVALID_COMMAND\n";
        case ErrorCode::NOT_FOUND:
            return "ERR NOT_FOUND\n";
        case ErrorCode::NOT_OWNER:
            return "ERR NOT_OWNER\n";
    }
    return{};
}
