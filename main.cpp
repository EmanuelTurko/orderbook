
#include <iostream>

#include "order_book.hpp"


int main(int argc, char* argv[]) {
    OrderBook ob{};

    const Order order1{10,5};
    const Order order2{5,1};
    ob.add(BUY,order1);
    ob.add(SELL,order2);

    for (const auto&[trc, ord] : ob.get()) {
        std::cout << "Transaction id: " << trc.getId() << " Transaction stamp: " << trc.getTimestamp().time_since_epoch().
                count() << " Transaction side: " << trc.getSideString() << "\n";
        std::cout << "Order quantity: " << ord.getQuantity() << " Order price : " << ord.getPrice() << "\n";

    }
    return 0;
}