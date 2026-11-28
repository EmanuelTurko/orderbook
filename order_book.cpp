#include "order_book.hpp"
template<>
auto OrderBook::isBetter<BUY>(const Price p) -> bool {
    return p <= _currentOrder->getPrice();
}
template<>
auto OrderBook::isBetter<SELL>(Price p) -> bool {
    return p >= _currentOrder->getPrice();
}
template<>
auto OrderBook::isBetter<BUY>(Price p1,Price p2) -> bool {
    return p1 < p2;
}
template<>
auto OrderBook::isBetter<SELL>(Price p1,Price p2) -> bool {
    return p1 > p2;
}