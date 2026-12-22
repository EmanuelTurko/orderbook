
#include <iostream>
#include <ranges>
#include <thread>

#include "session.hpp"
#include "tcp_listener.hpp"


namespace {
constexpr std::size_t BUFFER_SIZE =  64;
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
           for (auto orders = std::views::values(book.get()); const auto &o: orders)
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
            if (auto order = book.find(cmd.id); order.has_value()) {
                sendAll(client,formatOrder(*order));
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
