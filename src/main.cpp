
#include <cstring>
#include <iostream>
#include <ranges>
#include <thread>
#include <sys/types.h>
#include <sys/socket.h>

#include "addr_info.hpp"
#include "order_book.hpp"
#include "file_descriptor.hpp"
#include "line_buffer.hpp"


namespace {
constexpr std::size_t BUFFER_SIZE =  64;

    struct NewOrder{OrderType type;Quantity qty;Price price;};
    struct View{};
    struct Trades{};
    struct Cancel {Id id;};
    struct Check {Id id;};
    using Command = std::variant<NewOrder,View,Trades,Cancel,Check>;

    auto toOrder(const NewOrder& order) -> Order {
        return Order{order.type,order.qty,order.price};
    }
    auto formatOrder(const Order& order) -> std::string {
        return std::format("Id: {}, Type: {}, Quantity: {}, Price: {}.\n",
            std::to_string(order.getId()),
            order.getTypeString(),
            std::to_string(order.getQuantity()),
            std::to_string(order.getPrice()));

    }
    auto formatTrade(const Trade& trade) -> std::string {
        auto time = std::format("{:%H:%M:%S}",
            std::chrono::zoned_time{std::chrono::current_zone(),
                std::chrono::floor<std::chrono::seconds>(trade.time)});

        return std::format("{}, buyId: {}, sellId: {}, Quantity: {}, Price: {}.\n",
            time,
             std::to_string(trade.buyId),
             std::to_string(trade.sellId),
             std::to_string(trade.qty),
             std::to_string(trade.price));
    }
    auto parseInt(std::string_view sv) -> std::optional<int>{
        int rv{};
        auto end = sv.data()+sv.size();
        auto [ptr,ec] = std::from_chars(sv.data(),end,rv);
        if (ec != std::errc{} || ptr != end || rv < 0) return std::nullopt;
        return std::optional{rv};
    }
    auto sendAll(FileDescriptor& to, std::string_view msg)-> bool {
        size_t sent{};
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

    auto describeResult(const OrderBook &book, Id id, Quantity original) -> std::string {
        if (auto it = book.get().find(id); it != book.get().end()) {
            auto qty = it->second.getQuantity();
            auto price = it->second.getPrice();
            if (qty == original)
                return std::format("ACK id:{} placed {}|{} successfully\n", id,qty,price);
            return std::format("PARTIAL id:{} filled {} resting {}|{}\n", id, original - qty, qty,price);
        }
        return std::format("FILLED id:{} qty {}\n", id, original);
    }
}

class TcpListener {
public:
    TcpListener() = delete;
    explicit TcpListener(const std::string& port) {

        struct addrinfo hints{};
        hints.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        hints.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP
        hints.ai_flags = AI_PASSIVE; // Fill in the IP for me

        AddrInfo info{port,hints};
        int yes{1};

        assert(&info);
        _sock = FileDescriptor(socket(info->ai_family,info->ai_socktype,info->ai_protocol));
        if (_sock.get() <0)
            throw std::runtime_error("socket" + std::string(strerror(errno)));
        if (setsockopt(_sock.get(),SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes) < 0)
            throw std::runtime_error("setsocketopt" + std::string(strerror(errno)));
        if (bind(_sock.get(),info->ai_addr,info->ai_addrlen) < 0)
            throw std::runtime_error("bind" + std::string(strerror(errno)));
        if (listen(_sock.get(),10) != 0)
            throw std::runtime_error("listen" + std::string(strerror(errno)));
    }
    auto accept() -> FileDescriptor {
        sockaddr_storage storage{};
        socklen_t size = sizeof storage;
        FileDescriptor fd(::accept(_sock.get(),reinterpret_cast<sockaddr*>(&storage),&size));

        return fd;
    }

private:
    FileDescriptor _sock{-1};
};

auto parseCommand(std::string_view line) -> std::optional<Command> {
    if (line.empty()) return std::nullopt;

    std::string_view rest{};
    auto sv = line.substr(0,line.find(' '));
    if (sv != line) rest = line.substr(sv.size()+1);

    if (sv == "view")
        return View{};
    if (sv == "trades")
        return Trades{};
    if (sv == "check") {
        if (auto id = parseInt(rest);
            id.has_value()) return Check{*id};
    }
    if (sv == "cancel") {
        if (auto id = parseInt(rest);
            id.has_value()) return Cancel{*id};
    }
    if (sv == "buy" || sv == "sell") {
        OrderType type = sv == "buy"? BUY : SELL;
        Price price{};
        Quantity qty{};
        auto pos = rest.find(' ');
        if (pos == std::string_view::npos) return std::nullopt;
        {
            auto opt = parseInt(rest.substr(0,pos));
            if (!opt) return std::nullopt;
            qty = *opt;
        }
        rest = rest.substr(pos+1);
        {
            auto opt = parseInt(rest);
            if (!opt) return std::nullopt;
            price = *opt;
        }
        return NewOrder{.type = type, .qty = qty, .price = price};
    }
    return std::nullopt;


}
void execute(Command& command,FileDescriptor& client,OrderBook& book) {
    struct CommandVisitor {
        FileDescriptor& client;
        OrderBook& book;

        auto operator()(const NewOrder& cmd) const -> void {
            auto o = toOrder(cmd);
            auto id = book.add(o);
            sendAll(client,describeResult(book,id,cmd.qty));
        }
        auto operator()(const View&) const -> void {
           if (book.get().empty()) {
               sendAll(client,"NO ORDERS\n");
               return;
           }
            for (const auto &o: book.get() | std::views::values)
                sendAll(client,formatOrder(o));
        }
        auto operator()(const Trades&) const ->void {
            if (book.trades().empty()) {
                sendAll(client,"NO TRADES\n");
                return;
            }
            for (const auto& trade : book.trades()) {
                sendAll(client,formatTrade(trade));
            }
        }
        auto operator()(const Check& cmd) const -> void {
            if (auto it = book.get().find(cmd.id); it != book.get().end()) {
                sendAll(client,formatOrder(it->second));
                return;
            }
            sendAll(client,"ERR unknown id\n");
        }
        auto operator()(const Cancel& cmd) const -> void {
            auto rv = book.remove(cmd.id);
            std::string str1 = std::format("order {} removed successfully\n",cmd.id);
            std::string str2 = "ERR\n";
            if (rv) sendAll(client,str1);
            else sendAll(client,str2);
        }

    };

    std::visit(CommandVisitor{client,book},command);
}
void handleClient(FileDescriptor client, OrderBook& book) {

    LineBuffer lb{};
    std::string str(BUFFER_SIZE,'\0');
    while (true) {
        auto bytes = recv(client,str);
        if (bytes <= 0) return;
        lb.append({str.data(),static_cast<size_t>(bytes)});
        while (auto line = lb.nextLine()) {
            auto command = parseCommand(*line);
            if (!command.has_value()) {
                sendAll(client,"ERR invalid command\n");
                continue;
            }
            execute(*command, client, book);
        }
    }
}
int main(int argc, char *argv[]) {
    Order order2{BUY,5,500};
    OrderBook ob{};
    ob.add(order2);

    try {
        TcpListener listener{"1234"};
        std::cout <<"running on port 1234...hehe" << "\n";
        while (true) {
            auto cfd = listener.accept();
            if (cfd.get() < 0) {
                perror("accept");
                continue;
            }
            std::thread t(handleClient,std::move(cfd),std::ref(ob));
            t.detach();
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;

}
