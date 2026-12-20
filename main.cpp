#include <iostream>

#include <string>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stdexcept>

#include "order_book.hpp"
#include "file_descriptor.hpp"


namespace {
    auto parseInt(std::string_view sv) -> std::optional<int>{
        int rv{};
        auto end = sv.data()+sv.size();
        auto [ptr,ec] = std::from_chars(sv.data(),end,rv);
        if (ec != std::errc{} || ptr != end || rv < 0) return std::nullopt;
        return std::optional{rv};
    }
    struct NewOrder{OrderType type;Quantity qty;Price price;};
    struct View{};
    struct Trades{};
    struct Cancel {Id id;};
    struct Check {Id id;};
    using Command = std::variant<NewOrder,View,Trades,Cancel,Check>;
    auto toOrder(const NewOrder& ord) -> Order {
        return Order{ord.type,ord.qty,ord.price};
    }
    auto send(FileDescriptor& fd, std::string_view msg) -> void{
        if (msg.empty()) return;

        ::send(fd.get(),msg.data(),msg.size(),0);
    }
}

class TcpListener {
public:
    TcpListener() = delete;
    explicit TcpListener(const std::string& port) {
        struct addrinfo req{}, *res{};
        int yes{1};
        req.ai_family = AF_INET; // Set IPv4 || AF_INET6 is IPv6
        req.ai_socktype = SOCK_STREAM; // TCP || SOCK_DGRAM is UDP
        req.ai_flags = AI_PASSIVE; // Fill in the IP for me

        if (auto info = getaddrinfo(nullptr,port.c_str(),&req,&res); info != 0) {
            throw std::runtime_error(std::string("getaddrinfo: ") + gai_strerror(info));
        }
        _sock = FileDescriptor(socket(res->ai_family,res->ai_socktype,res->ai_protocol));
        if (_sock.get() <0)
            throw std::runtime_error("socket");
        setsockopt(_sock.get(),SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
        if (bind(_sock.get(),res->ai_addr,res->ai_addrlen) < 0)
            throw std::runtime_error("bind");
        if (listen(_sock.get(),10) != 0)
            throw std::runtime_error("listen");
        freeaddrinfo(res);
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

            std::string str;
            if (id) str = std::format("OK order id:{} ",id);
            else str = "test";
            send(client,str);
        }
        auto operator()(const View&) const -> void {
            for (const auto& [id,order] : book.get()) {
                auto str = "id: " + std::to_string(id) + " " + order.print().rdbuf()->str() + " " + std::to_string(book.trades().size());

                send(client,str);
            }
        }
        auto operator()(const Trades&) const ->void {
            for (const auto&[time, buyId, sellId, qty, price] : book.trades()) {
                std::cout << time.time_since_epoch() << " " <<
                "buyId: " << buyId << " " <<
                "sellId: "<< sellId << " " <<
                "quantity: "<< qty << " " <<
                "price: " << price << " \n";
            }
        }
        auto operator()(const Check& cmd) const -> void {
            if (auto it = book.get().find(cmd.id); it != book.get().end()) {
                std::string str = std::format("{} {}\n",it->second.getTypeString(),it->second.getPrice());;
                send(client,str);
            }
        }
        auto operator()(const Cancel& cmd) const -> void {
            auto rv = book.remove(cmd.id);
            std::string str1 = std::format("order {} removed successfully\n",cmd.id);
            std::string str2 = "ERR\n";
            if (rv) send(client,str1);
            else send(client,str2);
        }

    };

    std::visit(CommandVisitor{client,book},command);
}
void handleClient(FileDescriptor& client, OrderBook& book) {
    {
        for (const auto& [id,order] : book.get()) {
            auto str = "id: " + std::to_string(id) + " " + order.print().rdbuf()->str();
            send(client.get(),str.c_str(),str.size(),0);
        }
    }


    char buf[64];
    ssize_t bytes;
    while (true) {
        if (bytes = recv(client.get(),buf,64-1,0); bytes < 0) {
            throw std::runtime_error("recv");
            return;
        }
        if (bytes == 0) return;
        buf[bytes-1]  = '\0';
        auto command = parseCommand(buf);
        if (!command.has_value()) {
            auto str = "ERR invalid command\n";
            auto size = strlen(str);
            send(client.get(),str,size,0);
            continue;
        }
        execute(*command,client,book);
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
            handleClient(cfd,ob);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return 0;

}
