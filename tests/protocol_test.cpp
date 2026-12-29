#include <limits>
#include <sys/socket.h>

#include <gtest/gtest.h>
#include "../src/server/protocol.hpp"
#include "../src/server/session.hpp"
#include "../src/network/line_buffer.hpp"

using enum Side;

// ---------- parseCommand ----------

TEST(ParseCommand, Buy) {
    auto cmd = parseCommand(0, "buy 5 10");
    ASSERT_TRUE(cmd.has_value());
    auto* order = std::get_if<NewOrder>(&*cmd);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->side, BUY);
    EXPECT_EQ(order->qty, 5);
    EXPECT_EQ(order->price, 10);
}

TEST(ParseCommand, Sell) {
    auto cmd = parseCommand(0, "sell 7 3");
    ASSERT_TRUE(cmd.has_value());
    auto* order = std::get_if<NewOrder>(&*cmd);
    ASSERT_NE(order, nullptr);
    EXPECT_EQ(order->side, SELL);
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

TEST(ParseCommand, NormalOrderIsGtc) {
    auto cmd = parseCommand(0, "buy 5 100");
    ASSERT_TRUE(cmd.has_value());
    EXPECT_EQ(toOrder(std::get<NewOrder>(*cmd)).getTimeInForce(), TimeInForce::GTC);
}

TEST(ParseCommand, IocReachesTheOrder) {
    auto cmd = parseCommand(3, "sell 5 100 ioc");
    ASSERT_TRUE(cmd.has_value());
    const auto order = toOrder(std::get<NewOrder>(*cmd));
    EXPECT_EQ(order.getTimeInForce(), TimeInForce::IOC) << "does toOrder pass it on?";
    EXPECT_EQ(order.getOwner(), 3);
    EXPECT_EQ(order.getSide(), SELL);
    EXPECT_EQ(order.getQuantity(), 5);
    EXPECT_EQ(order.getPrice(), 100);
}

TEST(ParseCommand, MarketAcceptsAnyPrice) {
    auto buy = parseCommand(0, "buy 10 market");
    ASSERT_TRUE(buy.has_value());
    const auto b = toOrder(std::get<NewOrder>(*buy));
    EXPECT_EQ(b.getTimeInForce(), TimeInForce::IOC);
    EXPECT_EQ(b.getQuantity(), 10);
    EXPECT_EQ(b.getPrice(), std::numeric_limits<Price>::max());

    auto sell = parseCommand(0, "sell 10 market");
    ASSERT_TRUE(sell.has_value());
    EXPECT_EQ(toOrder(std::get<NewOrder>(*sell)).getPrice(), 1);
}

TEST(ParseCommand, RejectsMalformedIocAndMarket) {
    for (auto bad : {"buy market", "buy ioc", "buy 10 ioc", "buy x market", "buy 10 market ioc",
                     "buy 10 100 market", "buy 10 100 fok", "buy 10 100ioc", "modify 0 5 market",
                     "modify 0 5 100 ioc"}) {
        EXPECT_FALSE(parseCommand(0, bad).has_value()) << "accepted: \"" << bad << "\"";
    }
}

TEST(ParseCommand, ModifyReadsIdQtyPrice) {
    auto cmd = parseCommand(0, "modify 12 5 100");
    ASSERT_TRUE(cmd.has_value());
    auto* m = std::get_if<Modify>(&*cmd);
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->id, 12);
    EXPECT_EQ(m->qty, 5);
    EXPECT_EQ(m->price, 100);
}

TEST(ParseCommand, RejectsMalformed) {
    for (auto bad : {"", "buy", "buy 5", "buy 5 x", "buy -5 10", "buy 5 10 extra",
                     "cancel", "cancel abc", "check -1", "hello", "view2",
                     "modify", "modify 1", "modify 1 5", "modify x 5 100", "modify 1 5 100 7"}) {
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
    auto add(OrderBook& book, Side type, Quantity qty, Price price, ClientId owner = -1) -> OrderBook::AddResult {
        if (owner == -1) owner = type == BUY ? 1 : 2;   // different clients by default
        Order order{owner, type, qty, price};
        return book.add(order);
    }
    auto place(OrderBook& book, Side type, Quantity qty, Price price, ClientId owner = -1) -> Id {
        return add(book, type, qty, price, owner).id;
    }

    // Runs one command like a real client would and returns the exact reply text.
    auto reply(OrderBook& book, ClientId owner, std::string_view line) -> std::string {
        int fds[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) return "socketpair failed";
        FileDescriptor server{fds[0]};
        FileDescriptor client{fds[1]};
        auto command = parseCommand(owner, line);
        if (!command) return "parse failed";
        Sessions sessions;
        SessionGuard guard(sessions, owner, server);
        execute(*command, owner, sessions, book);
        char buf[512];
        const auto n = ::recv(client.get(), buf, sizeof buf, MSG_DONTWAIT);
        return n > 0 ? std::string(buf, static_cast<size_t>(n)) : "no reply";
    }
}

TEST(DescribeResult, AckWhenNothingTraded) {
    OrderBook book;
    const auto ar = add(book, SELL, 5, 10);
    EXPECT_EQ(describeResult("SELL", 10, ar),
              std::format("ACK id={} side=SELL qty=5 price=10\n", ar.id));
}

TEST(DescribeResult, PartialWhenSomeTraded) {
    OrderBook book;
    place(book, SELL, 3, 10);
    const auto ar = add(book, BUY, 10, 10);
    EXPECT_EQ(describeResult("BUY", 10, ar),
              std::format("PARTIAL id={} filled=3 resting=7 price=10\n", ar.id));
}

TEST(DescribeResult, FilledShowsAverageOfTradePrices) {
    OrderBook book;
    place(book, SELL, 5, 100);
    place(book, SELL, 5, 102);
    const auto ar = add(book, BUY, 10, 105);
    EXPECT_EQ(describeResult("BUY", 105, ar),
              std::format("FILLED id={} qty=10 avg=101.00\n", ar.id));
}

TEST(DescribeResult, AverageKeepsDecimals) {
    OrderBook book;
    place(book, SELL, 1, 100);
    place(book, SELL, 2, 101);
    const auto ar = add(book, BUY, 3, 105);
    EXPECT_EQ(describeResult("BUY", 105, ar),
              std::format("FILLED id={} qty=3 avg=100.67\n", ar.id));
}

// Edge case: 50,000 * 50,000 does not fit in an int
TEST(DescribeResult, AverageOfHugeOrder) {
    OrderBook book;
    place(book, SELL, 50'000, 50'000);
    const auto ar = add(book, BUY, 50'000, 50'000);
    EXPECT_EQ(describeResult("BUY", 50'000, ar),
              std::format("FILLED id={} qty=50000 avg=50000.00\n", ar.id));
}

// ---------- replies as the client sees them ----------

TEST(Reply, AckShowsSideAndQuantity) {
    OrderBook book;
    EXPECT_EQ(reply(book, 1, "buy 5 100"), "ACK id=0 side=BUY qty=5 price=100\n");
    EXPECT_EQ(reply(book, 1, "sell 4 200"), "ACK id=1 side=SELL qty=4 price=200\n");
}

TEST(Reply, PartialThenFilled) {
    OrderBook book;
    EXPECT_EQ(reply(book, 1, "sell 3 100"), "ACK id=0 side=SELL qty=3 price=100\n");
    EXPECT_EQ(reply(book, 2, "buy 10 100"), "PARTIAL id=1 filled=3 resting=7 price=100\n");
    EXPECT_EQ(reply(book, 1, "sell 7 100"), "FILLED id=2 qty=7 avg=100.00\n");
}

TEST(Reply, ZeroQuantityOrPriceIsRejected) {
    OrderBook book;
    EXPECT_EQ(reply(book, 1, "buy 0 100"), "ERR INVALID_COMMAND\n");
    EXPECT_EQ(reply(book, 1, "buy 5 0"), "ERR INVALID_COMMAND\n");
    EXPECT_TRUE(book.get().empty());
}

TEST(Reply, IocCancelsTheRest) {
    OrderBook book;
    reply(book, 2, "sell 4 100");
    EXPECT_EQ(reply(book, 1, "buy 10 100 ioc"), "PARTIAL id=1 filled=4 cancelled=6\n");
    EXPECT_TRUE(book.get().empty());
}

TEST(Reply, IocWithNothingToTrade) {
    OrderBook book;
    reply(book, 2, "sell 4 101");
    EXPECT_EQ(reply(book, 1, "buy 10 100 ioc"), "CANCELLED id=1 qty=10\n");
    EXPECT_EQ(book.get().size(), 1u);
}

TEST(Reply, IocFilledLooksLikeAnyOther) {
    OrderBook book;
    reply(book, 2, "sell 10 100");
    EXPECT_EQ(reply(book, 1, "buy 10 100 ioc"), "FILLED id=1 qty=10 avg=100.00\n");
}

TEST(Reply, MarketTakesTheBestPricesFirst) {
    OrderBook book;
    reply(book, 2, "sell 5 105");
    reply(book, 2, "sell 5 100");
    EXPECT_EQ(reply(book, 1, "buy 10 market"), "FILLED id=2 qty=10 avg=102.50\n");

    reply(book, 1, "buy 5 90");
    reply(book, 1, "buy 5 95");
    EXPECT_EQ(reply(book, 2, "sell 6 market"), "FILLED id=5 qty=6 avg=94.17\n");
}

TEST(Reply, MarketOnAnEmptyBook) {
    OrderBook book;
    EXPECT_EQ(reply(book, 1, "buy 10 market"), "CANCELLED id=0 qty=10\n");
    EXPECT_EQ(reply(book, 1, "sell 10 market"), "CANCELLED id=1 qty=10\n");
    EXPECT_EQ(reply(book, 1, "buy 0 market"), "ERR INVALID_COMMAND\n");
    EXPECT_TRUE(book.get().empty());
}

TEST(Reply, ModifyShowsTheNewValues) {
    OrderBook book;
    reply(book, 1, "buy 5 100");
    EXPECT_EQ(reply(book, 1, "modify 0 3 100"), "MODIFIED id=0 qty=3 price=100\n");
    EXPECT_EQ(reply(book, 1, "modify 0 9 95"), "MODIFIED id=0 qty=9 price=95\n");
    EXPECT_EQ(reply(book, 1, "check 0"), "ORDER id=0 side=BUY qty=9 price=95\n");
}

TEST(Reply, ModifyThatTradesLooksLikeANewOrder) {
    OrderBook book;
    reply(book, 2, "sell 2 105");
    reply(book, 1, "buy 5 100");
    EXPECT_EQ(reply(book, 1, "modify 1 5 105"), "PARTIAL id=1 filled=2 resting=3 price=105\n");
    reply(book, 2, "sell 3 110");
    EXPECT_EQ(reply(book, 1, "modify 1 3 110"), "FILLED id=1 qty=3 avg=110.00\n");
}

TEST(Reply, ModifyErrors) {
    OrderBook book;
    reply(book, 1, "buy 5 100");
    EXPECT_EQ(reply(book, 1, "modify 7 5 100"), "ERR NOT_FOUND\n");
    EXPECT_EQ(reply(book, 2, "modify 0 5 100"), "ERR NOT_OWNER\n");
    EXPECT_EQ(reply(book, 1, "modify 0 0 100"), "ERR INVALID_COMMAND\n");
    EXPECT_EQ(reply(book, 1, "modify 0 5 0"), "ERR INVALID_COMMAND\n");
    EXPECT_EQ(reply(book, 1, "check 0"), "ORDER id=0 side=BUY qty=5 price=100\n");
}

// ---------- formatters ----------

TEST(FormatOrder, KeyValueShape) {
    OrderBook book;
    auto id = place(book, BUY, 4, 99);
    auto order = book.find(id);
    ASSERT_TRUE(order.has_value());
    EXPECT_EQ(formatOrder(*order), std::format("ORDER id={} side=BUY qty=4 price=99\n", id));
}

namespace {
    auto makeTrade() -> Trade {
        return Trade{.time = system_clock::now(), .buyer = 1, .buyId = 10,
                     .seller = 2, .sellId = 20, .qty = 5, .price = 100};
    }
}

TEST(FormatTrade, IsAnonymous) {
    auto t = makeTrade();
    auto line = formatTrade(t);
    EXPECT_EQ(line, std::format("TRADE time={} qty=5 price=100\n", t.getLocalTime()));
    EXPECT_EQ(line.find("id="), std::string::npos) << "public tape leaks an id: " << line;
}

TEST(FormatTrade, TimeIsHHMMSS) {
    auto time = makeTrade().getLocalTime();
    ASSERT_EQ(time.size(), 8u) << time;
    EXPECT_EQ(time[2], ':');
    EXPECT_EQ(time[5], ':');
}

TEST(FormatHistory, BuyerSeesBoughtWithBuyId) {
    auto t = makeTrade();
    EXPECT_EQ(formatHistory(1, t),
              std::format("BOUGHT id=10 qty=5 price=100 time={}\n", t.getLocalTime()));
}

TEST(FormatHistory, SellerSeesSoldWithSellId) {
    auto t = makeTrade();
    EXPECT_EQ(formatHistory(2, t),
              std::format("SOLD id=20 qty=5 price=100 time={}\n", t.getLocalTime()));
}

TEST(ParseCommand, History) {
    auto cmd = parseCommand(0, "history");
    ASSERT_TRUE(cmd.has_value());
    EXPECT_TRUE(std::holds_alternative<Histories>(*cmd));
}

// ---------- formatLevel ----------

TEST(FormatLevel, BuySideIsBid) {
    EXPECT_EQ(formatLevel(BUY, OrderBook::Level{100, 16, 2}), "BID price=100 qty=16 orders=2\n");
}

TEST(FormatLevel, SellSideIsAsk) {
    EXPECT_EQ(formatLevel(SELL, OrderBook::Level{110, 10, 1}), "ASK price=110 qty=10 orders=1\n");
}

TEST(FormatFill, KeyValueShape) {
    EXPECT_EQ(formatFill({.owner = 7, .id = 2, .qty = 2, .price = 100, .remaining = 4}),
              "FILL id=2 qty=2 price=100 remaining=4\n");
}
