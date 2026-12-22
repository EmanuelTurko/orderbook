#include <gtest/gtest.h>
#include "protocol.hpp"
#include "line_buffer.hpp"

// ---------- parseCommand ----------

TEST(ParseCommand, Buy) {
    auto cmd = parseCommand(0, "buy 5 10");
    ASSERT_TRUE(cmd.has_value());
    auto* order = std::get_if<NewOrder>(&*cmd);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->type, BUY);
    EXPECT_EQ(order->qty, 5);
    EXPECT_EQ(order->price, 10);
}

TEST(ParseCommand, Sell) {
    auto cmd = parseCommand(0, "sell 7 3");
    ASSERT_TRUE(cmd.has_value());
    auto* order = std::get_if<NewOrder>(&*cmd);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->type, SELL);
    EXPECT_EQ(order->qty, 7);
    EXPECT_EQ(order->price, 3);
}

TEST(ParseCommand, OwnerComesFromSessionNotText) {
    auto cmd = parseCommand(42, "buy 5 10");
    ASSERT_TRUE(cmd.has_value());
    auto* order = std::get_if<NewOrder>(&*cmd);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->owner, 42);
}

TEST(ParseCommand, Mine) {
    auto cmd = parseCommand(3, "mine");
    ASSERT_TRUE(cmd.has_value());
    EXPECT_TRUE(std::holds_alternative<Mine>(*cmd));
}

TEST(ParseCommand, ViewAndTrades) {
    auto view = parseCommand(0, "view");
    ASSERT_TRUE(view.has_value());
    EXPECT_TRUE(std::holds_alternative<View>(*view));

    auto trades = parseCommand(0, "trades");
    ASSERT_TRUE(trades.has_value());
    EXPECT_TRUE(std::holds_alternative<Trades>(*trades));
}

TEST(ParseCommand, CancelAndCheck) {
    auto cancel = parseCommand(0, "cancel 0");
    ASSERT_TRUE(cancel.has_value());
    auto* c = std::get_if<Cancel>(&*cancel);
    ASSERT_NE(c, nullptr);
    EXPECT_EQ(c->id, 0);

    auto check = parseCommand(0, "check 12");
    ASSERT_TRUE(check.has_value());
    auto* k = std::get_if<Check>(&*check);
    ASSERT_NE(k, nullptr);
    EXPECT_EQ(k->id, 12);
}

TEST(ParseCommand, RejectsMalformed) {
    for (auto bad : {"", "buy", "buy 5", "buy 5 x", "buy -5 10", "buy 5 10 extra",
                     "cancel", "cancel abc", "check -1", "hello", "view2"}) {
        EXPECT_FALSE(parseCommand(0, bad).has_value()) << "accepted: \"" << bad << "\"";
    }
}

// Current behaviour, pinned on purpose. Change these if you decide otherwise.
TEST(ParseCommand, IsCaseSensitive) {
    EXPECT_FALSE(parseCommand(0, "BUY 5 10").has_value());
}
TEST(ParseCommand, RejectsDoubleSpace) {
    EXPECT_FALSE(parseCommand(0, "buy  5 10").has_value());
}

// ---------- LineBuffer ----------

TEST(LineBuffer, OneLine) {
    LineBuffer lb;
    lb.append("view\n");
    EXPECT_EQ(lb.nextLine(), "view");
    EXPECT_EQ(lb.nextLine(), std::nullopt);
}

TEST(LineBuffer, TwoLinesInOneAppend) {
    LineBuffer lb;
    lb.append("view\nbuy 5 10\n");
    EXPECT_EQ(lb.nextLine(), "view");
    EXPECT_EQ(lb.nextLine(), "buy 5 10");
    EXPECT_EQ(lb.nextLine(), std::nullopt);
}

TEST(LineBuffer, LineSplitAcrossAppends) {
    LineBuffer lb;
    lb.append("vi");
    EXPECT_EQ(lb.nextLine(), std::nullopt);
    lb.append("ew\n");
    EXPECT_EQ(lb.nextLine(), "view");
}

TEST(LineBuffer, KeepsPartialTail) {
    LineBuffer lb;
    lb.append("view\nbuy 5");
    EXPECT_EQ(lb.nextLine(), "view");
    EXPECT_EQ(lb.nextLine(), std::nullopt);
    lb.append(" 10\n");
    EXPECT_EQ(lb.nextLine(), "buy 5 10");
}

TEST(LineBuffer, StripsCarriageReturn) {
    LineBuffer lb;
    lb.append("view\r\n");
    EXPECT_EQ(lb.nextLine(), "view");
}

TEST(LineBuffer, EmptyLine) {
    LineBuffer lb;
    lb.append("\n");
    EXPECT_EQ(lb.nextLine(), "");
    EXPECT_EQ(lb.nextLine(), std::nullopt);
}

// ---------- describeResult ----------

namespace {
    auto place(OrderBook& book, OrderType type, Quantity qty, Price price) -> Id {
        Order order{type == BUY ? 1 : 2, type, qty, price};   // different clients

        return book.add(order);
    }
}

TEST(DescribeResult, AckWhenNothingTraded) {
    OrderBook book;
    auto id = place(book, SELL, 5, 10);
    auto reply = describeResult(book, id, 5);
    EXPECT_TRUE(reply.starts_with("ACK")) << reply;
    EXPECT_TRUE(reply.ends_with("\n"));
}

TEST(DescribeResult, FilledWhenFullyTraded) {
    OrderBook book;
    place(book, SELL, 5, 10);
    auto id = place(book, BUY, 2, 10);
    auto reply = describeResult(book, id, 2);
    EXPECT_TRUE(reply.starts_with("FILLED")) << reply;
}

TEST(DescribeResult, PartialWhenSomeTraded) {
    OrderBook book;
    place(book, SELL, 3, 10);
    auto id = place(book, BUY, 10, 10);
    auto reply = describeResult(book, id, 10);
    EXPECT_TRUE(reply.starts_with("PARTIAL")) << reply;
    EXPECT_NE(reply.find("filled 3"), std::string::npos) << reply;
    EXPECT_NE(reply.find("resting 7"), std::string::npos) << reply;
}
