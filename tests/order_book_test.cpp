#include <gtest/gtest.h>
#include "order_book.hpp"

namespace {
    // add() takes Order&, so every order needs a named variable.
    auto place(OrderBook& book, OrderType type, Quantity qty, Price price, ClientId owner = -1) -> Id {
        // default: buyers are client 1, sellers client 2, so they may trade with each other
        if (owner == -1) owner = (type == BUY) ? 1 : 2;
        Order order{owner, type, qty, price};
        return book.add(order);
    }
}

TEST(OrderBook, RestsWhenNoCross) {
    OrderBook book;
    place(book, BUY, 5, 10);
    place(book, SELL, 5, 11);

    EXPECT_EQ(book.get().size(), 2u);
    EXPECT_TRUE(book.trades().empty());
}

TEST(OrderBook, FullFillAtRestingPrice) {
    OrderBook book;
    place(book, SELL, 5, 10);
    place(book, BUY, 5, 12);

    EXPECT_TRUE(book.get().empty());
    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].qty, 5);
    EXPECT_EQ(book.trades()[0].price, 10);   // resting order's price, not 12
}

TEST(OrderBook, PartialFillRestsRemainder) {
    OrderBook book;
    place(book, SELL, 5, 10);
    const auto buyId = place(book, BUY, 8, 10);

    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].qty, 5);
    ASSERT_EQ(book.get().size(), 1u);
    ASSERT_TRUE(book.get().contains(buyId));
    EXPECT_EQ(book.get().at(buyId).getQuantity(), 3);
}

TEST(OrderBook, SweepsBestPriceFirst) {
    OrderBook book;
    place(book, SELL, 5, 11);
    place(book, SELL, 5, 10);
    place(book, BUY, 10, 11);

    ASSERT_EQ(book.trades().size(), 2u);
    EXPECT_EQ(book.trades()[0].price, 10);
    EXPECT_EQ(book.trades()[1].price, 11);
    EXPECT_TRUE(book.get().empty());
}

TEST(OrderBook, SellSweepsHighestBidFirst) {
    OrderBook book;
    place(book, BUY, 5, 9);
    place(book, BUY, 5, 10);
    place(book, SELL, 10, 9);

    ASSERT_EQ(book.trades().size(), 2u);
    EXPECT_EQ(book.trades()[0].price, 10);
    EXPECT_EQ(book.trades()[1].price, 9);
}

TEST(OrderBook, EqualPriceCrosses) {
    OrderBook book;
    place(book, BUY, 5, 10);
    place(book, SELL, 5, 10);

    EXPECT_EQ(book.trades().size(), 1u);
    EXPECT_TRUE(book.get().empty());
}

TEST(OrderBook, TimePriorityOnTie) {
    OrderBook book;
    const auto first = place(book, SELL, 5, 10);
    const auto second = place(book, SELL, 5, 10);
    place(book, BUY, 5, 10);

    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].sellId, first);
    EXPECT_TRUE(book.get().contains(second));
    EXPECT_FALSE(book.get().contains(first));
}

TEST(OrderBook, SameSideNeverTrades) {
    OrderBook book;
    place(book, BUY, 5, 500);
    place(book, BUY, 5, 10);

    EXPECT_EQ(book.get().size(), 2u);
    EXPECT_TRUE(book.trades().empty());
}

TEST(OrderBook, NoCrossWhenSellAboveBuy) {
    OrderBook book;
    place(book, SELL, 5, 11);
    place(book, BUY, 5, 10);

    EXPECT_EQ(book.get().size(), 2u);
    EXPECT_TRUE(book.trades().empty());
}

TEST(OrderBook, SelfTradeIsSkipped) {
    OrderBook book;
    place(book, SELL, 5, 10, 7);
    place(book, BUY, 5, 10, 7);   // same client: must not trade with itself

    EXPECT_TRUE(book.trades().empty());
    EXPECT_EQ(book.get().size(), 2u);
}

TEST(OrderBook, SelfTradeSkipsToNextClient) {
    OrderBook book;
    place(book, SELL, 5, 10, 7);  // own order, better price
    place(book, SELL, 5, 11, 8);  // someone else's
    place(book, BUY, 5, 11, 7);

    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].price, 11);
}

TEST(OrderBook, IdsAreUnique) {
    OrderBook book;
    const auto a = place(book, BUY, 1, 1);
    const auto b = place(book, BUY, 1, 2);
    const auto c = place(book, BUY, 1, 3);

    EXPECT_NE(a, b);
    EXPECT_NE(b, c);
    EXPECT_NE(a, c);
}

TEST(OrderBook, FilledOrderStillHasId) {
    OrderBook book;
    place(book, SELL, 5, 10);
    const auto buyId = place(book, BUY, 5, 10);

    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].buyId, buyId);
    EXPECT_FALSE(book.get().contains(buyId));
}

TEST(OrderBook, TradeSidesRecordedRight) {
    OrderBook book;
    const auto restingBuy = place(book, BUY, 5, 10);
    const auto incomingSell = place(book, SELL, 5, 10);

    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].buyId, restingBuy);
    EXPECT_EQ(book.trades()[0].sellId, incomingSell);
}

TEST(OrderBook, RemoveOwnOrder) {
    OrderBook book;
    const auto id = place(book, BUY, 5, 10, 7);

    EXPECT_EQ(book.remove(7, id), RemoveResult::Removed);
    EXPECT_FALSE(book.get().contains(id));
}

TEST(OrderBook, RemoveSomeoneElsesOrder) {
    OrderBook book;
    const auto id = place(book, BUY, 5, 10, 7);

    EXPECT_EQ(book.remove(8, id), RemoveResult::NotOwner);
    EXPECT_TRUE(book.get().contains(id));   // still there
}

TEST(OrderBook, RemoveMissing) {
    OrderBook book;
    EXPECT_EQ(book.remove(0, 12345), RemoveResult::NotFound);
}

TEST(OrderBook, OrdersOfFiltersByOwner) {
    OrderBook book;
    place(book, BUY, 5, 10, 1);
    place(book, BUY, 6, 11, 2);
    place(book, SELL, 7, 50, 1);

    const auto mine = book.getOrdersOf(1);
    ASSERT_EQ(mine.size(), 2u);
    for (const auto& order : mine) EXPECT_EQ(order.getOwner(), 1);
    EXPECT_TRUE(book.getOrdersOf(3).empty());
}

TEST(OrderBook, FindReturnsCopyOrNothing) {
    OrderBook book;
    const auto id = place(book, BUY, 5, 10);

    auto found = book.find(id);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->getQuantity(), 5);
    EXPECT_FALSE(book.find(id + 100).has_value());
}
