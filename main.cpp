


#include <iostream>
#include <vector>

enum Side {BUY,SELL};
int idNum = 1;
auto idMaker() -> int {
    return idNum++;
}
class Order {
public:
    Order() {
        _id = idMaker();
    };
    Order(int quantity,int price) :
    _quantity(quantity),
    _price(price){
        _id = idMaker();
    };
    [[nodiscard]] auto getId() const -> int {
        return _id;
    }
    [[nodiscard]] auto getQuantity() const -> int {
        return _quantity;
    }
    [[nodiscard]] auto getPrice() const -> int {
        return _price;
    }


private:
    int _id{};
    int _quantity{};
    int _price{};

};

int main(int argc, char* argv[]) {
    std::vector<Order> orders;
    int quantity,price;
    while (idNum < 3) {
        std::cout << "order " << idNum << "\nenter quantity: \n";
        std::cin >> quantity;
        std::cout << "enter price: \n";
        std::cin >> price;
        orders.emplace_back(quantity,price);
    }
    for (const auto& order : orders) {
        std::cout << "id: " << order.getId() << "\nquantity: " << order.getQuantity() << "\nprice: " << order.getPrice() << "\n";
    }
    return 0;
}