#include "session.hpp"

#include <ranges>
#include <sys/socket.h>
constexpr std::size_t BUFFER_SIZE = 64;

auto sendAll(FileDescriptor &to, std::string msg) -> bool {
    size_t sent{};
    while (sent < msg.size()) {
        auto bytes = ::send(to.get(), msg.data() + sent, msg.size() - sent,MSG_NOSIGNAL);
        if (bytes < 0) return false;
        sent += bytes;
    }
    return true;
}

auto recv(FileDescriptor &from, std::string &msg) -> ssize_t {
    ssize_t bytes;
    if (bytes = ::recv(from.get(), msg.data(), msg.size(), 0); bytes < 0) {
        perror("recv");
        return -1;
    }
    return bytes;
}

auto execute(Command &command, FileDescriptor &client, ClientId self, OrderBook &book) -> void {
    struct CommandVisitor {
        FileDescriptor &client;
        ClientId &self;
        OrderBook &book;

        auto operator()(const NewOrder &cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sendAll(client,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            auto o = toOrder(cmd);
            const auto ar = book.add(o);
            sendAll(client, describeResult(o.getSideString(),o.getPrice(),ar,cmd.tif));
        }
        auto operator()(const Modify& cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sendAll(client,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            switch (const auto result = book.modify(self,cmd.id,cmd.qty,cmd.price); result.status) {
                case OrderBook::ModifyStatus::Modified:
                    if (result.mr.tr.filled == 0)
                        sendAll(client, std::format("MODIFIED id={} qty={} price={}\n", cmd.id, cmd.qty, cmd.price));
                    else
                        sendAll(client, describeResult("", cmd.price, {cmd.id, result.mr}));
                    return;
                case OrderBook::ModifyStatus::NotOwner:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::ModifyStatus::NotFound:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }
        auto operator()(const View &) const -> void {
            sendAll(client, "BOOK\n");
            auto [asks,bids] = book.depth();
            for (const auto &ask: asks)
                sendAll(client, formatLevel(Side::SELL,ask));
            if (!asks.empty() && !bids.empty())
                sendAll(client, std::format("SPREAD {}\n", asks.back().price - bids.front().price));
            for (const auto &bid: bids)
                sendAll(client, formatLevel(Side::BUY,bid));
            sendAll(client, "END\n");
        }

        auto operator()(const Trades &) const -> void {
            for (const auto trades = book.trades(); const auto &t: trades)
                sendAll(client, formatTrade(t));
            sendAll(client, "END\n");
        }

        auto operator()(const Mine &) const -> void {
            for (const auto orders = book.getOrdersOf(self);
                 const auto &o: orders)
                sendAll(client, formatOrder(o));
            sendAll(client, "END\n");
        }

        auto operator()(const Check &cmd) const -> void {
            if (const auto order = book.find(cmd.id); order.has_value()) {
                if (order->getOwner() == self) {
                    sendAll(client, formatOrder(*order));
                    return;
                }
                sendAll(client, errorCodeStr(ErrorCode::NOT_OWNER));
                return;
            }
            sendAll(client, errorCodeStr(ErrorCode::NOT_FOUND));
        }

        auto operator()(const Cancel &cmd) const -> void {
            switch (auto result = book.cancel(self, cmd.id); result.status) {
                case OrderBook::RemoveStatus::Removed:
                    assert(result.qty);
                    sendAll(client, std::format("CANCELLED id={} qty={}\n", cmd.id, *result.qty));
                    return;
                case OrderBook::RemoveStatus::NotOwner:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::RemoveStatus::NotFound:
                    sendAll(client, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }

        auto operator()(const Histories &) const -> void {
            if (const auto history = book.getHistoryOf(self); !history.empty()) {
                for (const auto &h: history)
                    sendAll(client, formatHistory(self, h));
            }
            sendAll(client, "END\n");
        }
    };

    std::visit(CommandVisitor{client, self, book}, command);
}

auto handleClient(FileDescriptor client, const ClientId owner, OrderBook &book) -> void {
    sendAll(client, std::format("WELCOME client={}\n", owner));
    LineBuffer lb{};
    std::string str(BUFFER_SIZE, '\0');
    while (true) {
        auto bytes = recv(client, str);
        if (bytes <= 0) return;
        lb.append({str.data(), static_cast<size_t>(bytes)});
        while (auto line = lb.nextLine()) {
            auto command = parseCommand(owner, *line);
            if (!command.has_value()) {
                sendAll(client, errorCodeStr(ErrorCode::INVALID_COMMAND));
                continue;
            }
            execute(*command, client, owner, book);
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
    return {};
}
