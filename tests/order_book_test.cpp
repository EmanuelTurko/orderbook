#include <gtest/gtest.h>
#include "../src/book/order_book.hpp"

using enum Side;

namespace {
    // add() takes Order&, so every order needs a named variable.
    auto place(OrderBook& book, Side type, Quantity qty, Price price, ClientId owner = -1) -> Id {
        // default: buyers are client 1, sellers client 2, so they may trade with each other
        if (owner == -1) owner = (type == BUY) ? 1 : 2;
        Order order{owner, type, qty, price};
        return book.add(order).id;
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

// ---------- cancel ----------

TEST(OrderBook, CancelReturnsRemainingQty) {
    OrderBook book;
    place(book, BUY, 3, 10);                    // client 1
    auto id = place(book, SELL, 10, 10);        // client 2, 3 traded, 7 resting
    auto r = book.cancel(2, id);
    EXPECT_EQ(r.status, OrderBook::RemoveStatus::Removed);
    ASSERT_TRUE(r.qty.has_value());
    EXPECT_EQ(*r.qty, 7);
    EXPECT_FALSE(book.find(id).has_value());
}

TEST(OrderBook, CancelSomeoneElsesKeepsOrder) {
    OrderBook book;
    auto id = place(book, BUY, 5, 10, 7);
    auto r = book.cancel(8, id);
    EXPECT_EQ(r.status, OrderBook::RemoveStatus::NotOwner);
    EXPECT_FALSE(r.qty.has_value());
    EXPECT_TRUE(book.find(id).has_value());
}

TEST(OrderBook, CancelMissing) {
    OrderBook book;
    auto r = book.cancel(0, 12345);
    EXPECT_EQ(r.status, OrderBook::RemoveStatus::NotFound);
    EXPECT_FALSE(r.qty.has_value());
}

// ---------- modify ----------

namespace {
    using Status = OrderBook::ModifyStatus;
}

TEST(Modify, LowerQtyKeepsPlace) {
    OrderBook book;
    auto first = place(book, SELL, 5, 100, 3);
    auto second = place(book, SELL, 5, 100, 4);

    auto r = book.modify(3, first, 3, 100);
    EXPECT_EQ(r.status, Status::Modified);
    EXPECT_EQ(r.mr.remaining, 3);
    EXPECT_EQ(r.mr.tr.filled, 0);
    EXPECT_EQ(book.find(first)->getQuantity(), 3);

    place(book, BUY, 3, 100);               // takes the one that is first in line
    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].sellId, first);
    EXPECT_EQ(book.find(second)->getQuantity(), 5);
}

TEST(Modify, SameQtyKeepsPlace) {
    OrderBook book;
    auto first = place(book, SELL, 5, 100, 3);
    place(book, SELL, 5, 100, 4);

    EXPECT_EQ(book.modify(3, first, 5, 100).status, Status::Modified);
    place(book, BUY, 5, 100);
    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].sellId, first);
}

TEST(Modify, HigherQtyGoesToTheBack) {
    OrderBook book;
    auto first = place(book, SELL, 5, 100, 3);
    auto second = place(book, SELL, 5, 100, 4);

    auto r = book.modify(3, first, 9, 100);
    EXPECT_EQ(r.status, Status::Modified);
    EXPECT_EQ(r.mr.remaining, 9);

    place(book, BUY, 5, 100);
    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].sellId, second);
    ASSERT_TRUE(book.find(first).has_value()) << "the id has to stay the same";
    EXPECT_EQ(book.find(first)->getQuantity(), 9);
}

TEST(Modify, PriceChangeMovesTheOrder) {
    OrderBook book;
    auto id = place(book, SELL, 5, 100);

    EXPECT_EQ(book.modify(2, id, 5, 110).status, Status::Modified);
    ASSERT_EQ(book.get().size(), 1u);
    ASSERT_TRUE(book.find(id).has_value()) << "the id has to stay the same";
    EXPECT_EQ(book.find(id)->getPrice(), 110);
    EXPECT_EQ(book.find(id)->getSide(), SELL);

    auto d = book.depth();
    ASSERT_EQ(d.asks.size(), 1u) << "the old order is still in the book";
    EXPECT_EQ(d.asks[0].price, 110);
    EXPECT_EQ(d.asks[0].orders, 1);

    place(book, BUY, 5, 100);               // nobody sells at 100 anymore
    EXPECT_TRUE(book.trades().empty());
}

TEST(Modify, LowerQtyAndNewPriceMovesToo) {
    OrderBook book;
    auto id = place(book, BUY, 5, 100);
    EXPECT_EQ(book.modify(1, id, 2, 90).status, Status::Modified);
    auto d = book.depth();
    ASSERT_EQ(d.bids.size(), 1u);
    EXPECT_EQ(d.bids[0].price, 90);
    EXPECT_EQ(d.bids[0].qty, 2);
}

TEST(Modify, NewPriceCanFillAtOnce) {
    OrderBook book;
    place(book, SELL, 5, 105);
    auto id = place(book, BUY, 5, 100);

    auto r = book.modify(1, id, 5, 105);
    EXPECT_EQ(r.status, Status::Modified);
    EXPECT_EQ(r.mr.remaining, 0);
    EXPECT_EQ(r.mr.tr.filled, 5);
    EXPECT_EQ(r.mr.tr.notional, 525);
    ASSERT_EQ(book.trades().size(), 1u);
    EXPECT_EQ(book.trades()[0].buyId, id);
    EXPECT_TRUE(book.get().empty());
}

TEST(Modify, NewPriceCanFillPartly) {
    OrderBook book;
    place(book, SELL, 2, 105);
    auto id = place(book, BUY, 5, 100);

    auto r = book.modify(1, id, 5, 105);
    EXPECT_EQ(r.mr.remaining, 3);
    EXPECT_EQ(r.mr.tr.filled, 2);
    ASSERT_TRUE(book.find(id).has_value());
    EXPECT_EQ(book.find(id)->getQuantity(), 3);
    EXPECT_EQ(book.find(id)->getPrice(), 105);
}

// The quantity in modify is what is left, not what the order started with
TEST(Modify, AfterAPartialFill) {
    OrderBook book;
    auto first = place(book, SELL, 5, 100, 3);
    place(book, SELL, 5, 100, 4);
    place(book, BUY, 2, 100);               // first has 3 left

    book.modify(3, first, 3, 100);          // changes nothing, keeps the place
    place(book, BUY, 3, 100);
    ASSERT_EQ(book.trades().size(), 2u);
    EXPECT_EQ(book.trades()[1].sellId, first);
    EXPECT_FALSE(book.find(first).has_value());
}

TEST(Modify, Missing) {
    OrderBook book;
    EXPECT_EQ(book.modify(1, 12345, 5, 100).status, Status::NotFound);
    EXPECT_TRUE(book.get().empty());
}

TEST(Modify, SomeoneElsesStaysTheSame) {
    OrderBook book;
    auto id = place(book, BUY, 5, 100, 7);
    EXPECT_EQ(book.modify(8, id, 1, 100).status, Status::NotOwner);
    EXPECT_EQ(book.modify(8, id, 5, 200).status, Status::NotOwner);
    ASSERT_TRUE(book.find(id).has_value());
    EXPECT_EQ(book.find(id)->getQuantity(), 5);
    EXPECT_EQ(book.find(id)->getPrice(), 100);
}

TEST(Modify, ThenCancel) {
    OrderBook book;
    auto id = place(book, BUY, 5, 100);
    book.modify(1, id, 8, 101);
    auto r = book.cancel(1, id);
    EXPECT_EQ(r.status, OrderBook::RemoveStatus::Removed);
    EXPECT_EQ(r.qty, 8);
    EXPECT_TRUE(book.depth().bids.empty());
}

// ---------- immediate or cancel ----------

namespace {
    auto placeIoc(OrderBook& book, Side side, Quantity qty, Price price, ClientId owner) -> OrderBook::AddResult {
        Order order{owner, side, qty, price, TimeInForce::IOC};
        return book.add(order);
    }
}

TEST(Ioc, LeftoverIsNotKept) {
    OrderBook book;
    place(book, SELL, 4, 100);
    auto r = placeIoc(book, BUY, 10, 100, 1);
    EXPECT_EQ(r.mr.tr.filled, 4);
    EXPECT_EQ(r.mr.remaining, 6);
    EXPECT_FALSE(book.find(r.id).has_value());
    EXPECT_TRUE(book.get().empty());
    EXPECT_TRUE(book.depth().bids.empty());
}

TEST(Ioc, FullFill) {
    OrderBook book;
    place(book, SELL, 10, 100);
    auto r = placeIoc(book, BUY, 10, 100, 1);
    EXPECT_EQ(r.mr.tr.filled, 10);
    EXPECT_EQ(r.mr.remaining, 0);
    EXPECT_TRUE(book.get().empty());
}

TEST(Ioc, NothingToTradeWith) {
    OrderBook book;
    place(book, SELL, 5, 101);
    auto r = placeIoc(book, BUY, 5, 100, 1);
    EXPECT_EQ(r.mr.tr.filled, 0);
    EXPECT_EQ(r.mr.remaining, 5);
    EXPECT_EQ(book.get().size(), 1u);       // only the seller
    EXPECT_TRUE(book.trades().empty());
}

TEST(Ioc, SellSide) {
    OrderBook book;
    place(book, BUY, 4, 100);
    auto r = placeIoc(book, SELL, 10, 100, 2);
    EXPECT_EQ(r.mr.tr.filled, 4);
    EXPECT_TRUE(book.get().empty());
    EXPECT_TRUE(book.depth().asks.empty());
}

TEST(Ioc, NormalOrderIsStillKept) {
    OrderBook book;
    place(book, SELL, 4, 100);
    auto id = place(book, BUY, 10, 100);
    ASSERT_TRUE(book.find(id).has_value());
    EXPECT_EQ(book.find(id)->getQuantity(), 6);
}

// ---------- fills: what the waiting side is told ----------

namespace {
    auto expectFill(const OrderBook::Fill& f, ClientId owner, Id id, Quantity qty, Price price, Quantity remaining) -> void {
        EXPECT_EQ(f.owner, owner);
        EXPECT_EQ(f.id, id);
        EXPECT_EQ(f.qty, qty);
        EXPECT_EQ(f.price, price);
        EXPECT_EQ(f.remaining, remaining);
    }
    auto send(OrderBook& book, Side side, Quantity qty, Price price, ClientId owner) -> OrderBook::MatchResult {
        Order order{owner, side, qty, price};
        return book.add(order).mr;
    }
}

TEST(Fills, NoneWhenNothingTrades) {
    OrderBook book;
    auto mr = send(book, SELL, 5, 100, 2);
    EXPECT_TRUE(mr.fills.empty());
    EXPECT_EQ(mr.remaining, 5);
}

TEST(Fills, OnePerWaitingOrder) {
    OrderBook book;
    auto first = place(book, SELL, 3, 100, 7);
    auto second = place(book, SELL, 6, 100, 9);

    auto mr = send(book, BUY, 5, 100, 1);
    ASSERT_EQ(mr.fills.size(), 2u);
    expectFill(mr.fills[0], 7, first, 3, 100, 0);
    expectFill(mr.fills[1], 9, second, 2, 100, 4);
    EXPECT_EQ(mr.tr.filled, 5);
    EXPECT_EQ(mr.remaining, 0);
}

// Each fill has the price of the waiting order, not the price of the new one
TEST(Fills, PriceOfTheWaitingOrder) {
    OrderBook book;
    auto cheap = place(book, SELL, 2, 100, 7);
    auto dear = place(book, SELL, 2, 103, 7);

    auto mr = send(book, BUY, 10, 105, 1);
    ASSERT_EQ(mr.fills.size(), 2u);
    expectFill(mr.fills[0], 7, cheap, 2, 100, 0);
    expectFill(mr.fills[1], 7, dear, 2, 103, 0);
    EXPECT_EQ(mr.remaining, 6);
}

TEST(Fills, WaitingBuyer) {
    OrderBook book;
    auto id = place(book, BUY, 5, 100, 7);
    auto mr = send(book, SELL, 2, 90, 1);
    ASSERT_EQ(mr.fills.size(), 1u);
    expectFill(mr.fills[0], 7, id, 2, 100, 3);
}

TEST(Fills, AlsoFromModify) {
    OrderBook book;
    auto seller = place(book, SELL, 5, 105, 7);
    auto buyer = place(book, BUY, 2, 100, 1);
    auto r = book.modify(1, buyer, 2, 105);
    ASSERT_EQ(r.mr.fills.size(), 1u);
    expectFill(r.mr.fills[0], 7, seller, 2, 105, 3);
}

// ---------- history ----------

TEST(OrderBook, HistoryHasOnlyMyTradesInOrder) {
    OrderBook book;
    place(book, SELL, 5, 100, 1);   // client 1 sells
    place(book, BUY, 5, 100, 2);    // client 2 buys -> trade 1 (1 sold, 2 bought)
    place(book, BUY, 3, 90, 1);     // client 1 buys
    place(book, SELL, 3, 90, 3);    // client 3 sells -> trade 2 (1 bought, 3 sold)

    auto h1 = book.getHistoryOf(1);
    ASSERT_EQ(h1.size(), 2u);
    EXPECT_EQ(h1[0].seller, 1);
    EXPECT_EQ(h1[1].buyer, 1);

    auto h2 = book.getHistoryOf(2);
    ASSERT_EQ(h2.size(), 1u);
    EXPECT_EQ(h2[0].buyer, 2);

    EXPECT_TRUE(book.getHistoryOf(99).empty());
}

// ---------- depth ----------

namespace {
    auto expectLevel(const OrderBook::Level& l, Price price, Quantity qty, int orders) -> void {
        EXPECT_EQ(l.price, price);
        EXPECT_EQ(l.qty, qty);
        EXPECT_EQ(l.orders, orders);
    }
}

TEST(Depth, EmptyBook) {
    OrderBook book;
    auto d = book.depth();
    EXPECT_TRUE(d.asks.empty());
    EXPECT_TRUE(d.bids.empty());
}

TEST(Depth, MergesSamePriceAndSortsHighestFirst) {
    OrderBook book;
    place(book, BUY, 5, 100);
    place(book, BUY, 11, 100);
    place(book, BUY, 2, 101);
    place(book, BUY, 5, 102);
    place(book, SELL, 10, 110);
    place(book, SELL, 4, 112);
    place(book, SELL, 1, 110);

    auto d = book.depth();
    ASSERT_EQ(d.asks.size(), 2u);
    expectLevel(d.asks[0], 112, 4, 1);
    expectLevel(d.asks[1], 110, 11, 2);   // best ask is last

    ASSERT_EQ(d.bids.size(), 3u);
    expectLevel(d.bids[0], 102, 5, 1);    // best bid is first
    expectLevel(d.bids[1], 101, 2, 1);
    expectLevel(d.bids[2], 100, 16, 2);
}

TEST(Depth, OneSidedBook) {
    OrderBook book;
    place(book, SELL, 3, 50);
    auto d = book.depth();
    ASSERT_EQ(d.asks.size(), 1u);
    EXPECT_TRUE(d.bids.empty());
}

TEST(Depth, ShowsRestingQtyAfterPartialFill) {
    OrderBook book;
    place(book, SELL, 10, 100);
    place(book, BUY, 4, 100);             // eats 4 of the 10
    auto d = book.depth();
    ASSERT_EQ(d.asks.size(), 1u);
    expectLevel(d.asks[0], 100, 6, 1);
    EXPECT_TRUE(d.bids.empty());
}

TEST(Depth, FilledAndCancelledOrdersDisappear) {
    OrderBook book;
    place(book, SELL, 5, 100);
    place(book, BUY, 5, 100);             // both fully filled
    auto id = place(book, BUY, 3, 90, 7);
    book.cancel(7, id);
    auto d = book.depth();
    EXPECT_TRUE(d.asks.empty());
    EXPECT_TRUE(d.bids.empty());
}
