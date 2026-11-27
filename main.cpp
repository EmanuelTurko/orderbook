
#include "order.hpp"

#include <iostream>
#include <vector>


int main(int argc, char* argv[]) {
    std::vector<Order> orders;

    while (orders.size() < 2) {
        int side,quantity,price;
        std::cout << "order " << orders.size() << "\nenter buy = 0, sell = 1: \n";
        std::cin >> side;
        std::cout << "enter quantity: \n";
        std::cin >> quantity;
        std::cout << "enter price: \n";
        std::cin >> price;
        orders.emplace_back(static_cast<Order::Side>(side),quantity,price);
    }
    for (const auto& order : orders) {
        std::cout <<
            "id: " << order.getId() <<
                "\nside: " << order.sidePrinter() <<
                "\nquantity: " << order.getQuantity() <<
                    "\nprice: " << order.getPrice() << "\n";
    }
    return 0;
}