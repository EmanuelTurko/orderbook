#include "session.hpp"
#include "../network/line_buffer.hpp"

#include <ranges>
#include <sys/socket.h>

#include "engine/blocking_queue.hpp"

namespace {
    constexpr std::size_t BUFFER_SIZE = 64;
    constexpr auto RECV = "recv";
    constexpr auto MODIFIED = "MODIFIED";
    constexpr auto BOOK = "BOOK\n";
    constexpr auto END = "END\n";
    constexpr auto SPREAD = "SPREAD";
    constexpr auto WELCOME = "WELCOME";
    constexpr auto CANCELLED = "CANCELLED";
}

auto sendAll(FileDescriptor &to,const std::string& msg) -> bool {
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
        perror(RECV);
        return -1;
    }
    return bytes;
}

auto execute(Command &command,ClientId owner,Sessions& sessions, OrderBook &book) -> void {
    struct CommandVisitor {
        ClientId &owner;
        Sessions &sessions;
        OrderBook &book;

        auto operator()(const NewOrder &cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sessions.send(owner,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            auto o = toOrder(cmd);
            const auto ar = book.add(o);
            sessions.send(owner,describeResult(o.getSideString(),o.getPrice(),ar,cmd.tif));
            for (const auto& fill : ar.mr.fills)
                sessions.send(fill.owner,formatFill(fill));
        }
        auto operator()(const Modify& cmd) const -> void {
            if (cmd.price <= 0 || cmd.qty <= 0) {
                sessions.send(owner,errorCodeStr(ErrorCode::INVALID_COMMAND));
                return;
            }
            switch (const auto result = book.modify(owner,cmd.id,cmd.qty,cmd.price); result.status) {
                case OrderBook::ModifyStatus::Modified:
                    if (result.mr.tr.filled == 0)
                        sessions.send(owner, std::format("{} id={} qty={} price={}\n",MODIFIED, cmd.id, cmd.qty, cmd.price));
                    else
                        sessions.send(owner, describeResult("", cmd.price, {cmd.id, result.mr}));
                    for (const auto& fill : result.mr.fills)
                        sessions.send(fill.owner,formatFill(fill));
                    return;
                case OrderBook::ModifyStatus::NotOwner:
                    sessions.send(owner, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::ModifyStatus::NotFound:
                    sessions.send(owner, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }
        auto operator()(const View &) const -> void {
            std::string msg{BOOK};
            auto [asks,bids] = book.depth();
            for (const auto &ask: asks)
                msg+= formatLevel(Side::SELL,ask);
            if (!asks.empty() && !bids.empty())
                msg += std::format("{} {}\n",SPREAD, asks.back().price - bids.front().price);
            for (const auto &bid: bids)
                msg += formatLevel(Side::BUY,bid);
            msg += END;
            sessions.send(owner,msg);
        }

        auto operator()(const Trades &) const -> void {
            std::string msg{};
            for (const auto trades = book.trades(); const auto &t: trades)
                msg += formatTrade(t);
            msg += END;
            sessions.send(owner, msg);
        }

        auto operator()(const Mine &) const -> void {
            std::string msg{};
            for (const auto orders = book.getOrdersOf(owner);
                 const auto &o: orders)
                msg+= formatOrder(o);
            msg += END;
            sessions.send(owner, msg);
        }

        auto operator()(const Check &cmd) const -> void {
            if (const auto order = book.find(cmd.id); order.has_value()) {
                if (order->getOwner() == owner) {
                    sessions.send(owner, formatOrder(*order));
                    return;
                }
                sessions.send(owner, errorCodeStr(ErrorCode::NOT_OWNER));
                return;
            }
            sessions.send(owner, errorCodeStr(ErrorCode::NOT_FOUND));
        }

        auto operator()(const Cancel &cmd) const -> void {
            switch (auto result = book.cancel(owner, cmd.id); result.status) {
                case OrderBook::RemoveStatus::Removed:
                    assert(result.qty);
                    sessions.send(owner, std::format("{} id={} qty={}\n",CANCELLED, cmd.id, *result.qty));
                    return;
                case OrderBook::RemoveStatus::NotOwner:
                    sessions.send(owner, errorCodeStr(ErrorCode::NOT_OWNER));
                    return;
                case OrderBook::RemoveStatus::NotFound:
                    sessions.send(owner, errorCodeStr(ErrorCode::NOT_FOUND));
            }
        }

        auto operator()(const Histories &) const -> void {
            std::string msg{};
            if (const auto history = book.getHistoryOf(owner); !history.empty()) {
                for (const auto &h: history)
                    msg += formatHistory(owner, h);
            }
            msg += END;
            sessions.send(owner, msg);
        }
    };

    std::visit(CommandVisitor{ owner,sessions, book}, command);
}

auto handleClient(const ClientId owner,FileDescriptor fd,BlockingQueue<Work>& queue,Sessions& sessions) -> void {
    SessionGuard guard(sessions,owner,fd);
    
    sessions.send(owner, std::format("{} client={}\n",WELCOME, owner));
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
            queue.push({owner,std::move(*command)});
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
