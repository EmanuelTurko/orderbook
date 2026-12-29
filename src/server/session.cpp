#include "session.hpp"
#include "../network/line_buffer.hpp"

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

auto execute(Command &command,ClientId owner,Sessions& sessions, OrderBook &book) -> void {
    struct CommandVisitor {
        ClientId &self;
        Sessions &sessions;
        OrderBook &book;

        auto operator()(const NewOrder &cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sessions.send(self,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            auto o = toOrder(cmd);
            const auto ar = book.add(o);
            sessions.send(self,describeResult(o.getSideString(),o.getPrice(),ar,cmd.tif));
            for (const auto& fill : ar.mr.fills)
                sessions.send(fill.owner,formatFill(fill));
        }
        auto operator()(const Modify& cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sessions.send(self,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            switch (const auto result = book.modify(self,cmd.id,cmd.qty,cmd.price); result.status) {
                case OrderBook::ModifyStatus::Modified:
                    if (result.mr.tr.filled == 0)
                        sessions.send(self, std::format("MODIFIED id={} qty={} price={}\n", cmd.id, cmd.qty, cmd.price));
                    else
                        sessions.send(self, describeResult("", cmd.price, {cmd.id, result.mr}));
                    for (const auto& fill : result.mr.fills)
                        sessions.send(fill.owner,formatFill(fill));
                    return;
                case OrderBook::ModifyStatus::NotOwner:
                    sessions.send(self, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::ModifyStatus::NotFound:
                    sessions.send(self, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }
        auto operator()(const View &) const -> void {
            sessions.send(self, "BOOK\n");
            auto [asks,bids] = book.depth();
            for (const auto &ask: asks)
                sessions.send(self, formatLevel(Side::SELL,ask));
            if (!asks.empty() && !bids.empty())
                sessions.send(self, std::format("SPREAD {}\n", asks.back().price - bids.front().price));
            for (const auto &bid: bids)
                sessions.send(self, formatLevel(Side::BUY,bid));
            sessions.send(self, "END\n");
        }

        auto operator()(const Trades &) const -> void {
            for (const auto trades = book.trades(); const auto &t: trades)
                sessions.send(self, formatTrade(t));
            sessions.send(self, "END\n");
        }

        auto operator()(const Mine &) const -> void {
            for (const auto orders = book.getOrdersOf(self);
                 const auto &o: orders)
                sessions.send(self, formatOrder(o));
            sessions.send(self, "END\n");
        }

        auto operator()(const Check &cmd) const -> void {
            if (const auto order = book.find(cmd.id); order.has_value()) {
                if (order->getOwner() == self) {
                    sessions.send(self, formatOrder(*order));
                    return;
                }
                sessions.send(self, errorCodeStr(ErrorCode::NOT_OWNER));
                return;
            }
            sessions.send(self, errorCodeStr(ErrorCode::NOT_FOUND));
        }

        auto operator()(const Cancel &cmd) const -> void {
            switch (auto result = book.cancel(self, cmd.id); result.status) {
                case OrderBook::RemoveStatus::Removed:
                    assert(result.qty);
                    sessions.send(self, std::format("CANCELLED id={} qty={}\n", cmd.id, *result.qty));
                    return;
                case OrderBook::RemoveStatus::NotOwner:
                    sessions.send(self, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::RemoveStatus::NotFound:
                    sessions.send(self, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }

        auto operator()(const Histories &) const -> void {
            if (const auto history = book.getHistoryOf(self); !history.empty()) {
                for (const auto &h: history)
                    sessions.send(self, formatHistory(self, h));
            }
            sessions.send(self, "END\n");
        }
    };

    std::visit(CommandVisitor{ owner,sessions, book}, command);
}

auto handleClient(const ClientId owner,FileDescriptor fd, OrderBook &book,Sessions& sessions) -> void {
    SessionGuard guard(sessions,owner,fd);
    
    sessions.send(owner, std::format("WELCOME client={}\n", owner));
    LineBuffer lb{};
    std::string str(BUFFER_SIZE, '\0');
    while (true) {
        auto bytes = recv(fd, str);
        if (bytes <= 0) return;
        lb.append({str.data(), static_cast<size_t>(bytes)});
        while (auto line = lb.nextLine()) {
            auto command = parseCommand(owner, *line);
            if (!command.has_value()) {
                sessions.send(owner, errorCodeStr(ErrorCode::INVALID_COMMAND));
                continue;
            }
            execute(*command,owner,sessions, book);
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
