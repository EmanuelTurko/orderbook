// Multi-threaded stress test for OrderBook.
// cmake -S . -B build-tsan -DOB_TSAN=ON -DCMAKE_BUILD_TYPE=Debug
// cmake --build build-tsan -j
// setarch -R ./build-tsan/ob_tests
#include <gtest/gtest.h>
#include "../src/book/order_book.hpp"

#include <map>
#include <random>
#include <set>
#include <thread>
#include <vector>

using enum Side;

namespace {
    constexpr int THREADS = 8;
    constexpr int ORDERS_PER_THREAD = 1000;

}

// ---------------------------------------------------------------------------

TEST(Stress, IdsAreUniqueUnderConcurrency) {
    OrderBook book;
    std::vector<std::vector<Id>> ids(THREADS);
    {
        std::vector<std::jthread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&book, &ids, t] {
                for (int i = 0; i < ORDERS_PER_THREAD; ++i) {
                    Order o{t, t % 2 ? BUY : SELL, 1, 1000 + t};   // never cross: no trades
                    ids[t].push_back(book.add(o).id);
                }
            });
    }   // jthreads join here

    std::set<Id> all;
    for (const auto& v : ids) all.insert(v.begin(), v.end());
    EXPECT_EQ(all.size(), static_cast<std::size_t>(THREADS * ORDERS_PER_THREAD));
}

TEST(Stress, QuantityIsConserved) {
    // For every client: qty placed == qty traded + qty still resting + qty cancelled.
    // A lost update (race) or double-fill breaks this equation.
    OrderBook book;

    struct Log {
        std::map<Id, std::pair<Side, Quantity>> placed;   // id -> side, original qty
        std::map<Id, Quantity> cancelled;                      // id -> qty returned by cancel
    };
    std::vector<Log> logs(THREADS);
    {
        std::vector<std::jthread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&book, &logs, t] {
                auto& log = logs[t];
                std::mt19937 rng(static_cast<unsigned>(t) * 7919u + 1);
                std::uniform_int_distribution<int> side(0, 1), qty(1, 20), price(95, 105), action(0, 9);
                std::vector<Id> mine;

                for (int i = 0; i < ORDERS_PER_THREAD; ++i) {
                    const Side type = side(rng) ? BUY : SELL;
                    const Quantity q = qty(rng);
                    Order o{t, type, q, price(rng)};
                    const Id id = book.add(o).id;
                    log.placed[id] = {type, q};
                    mine.push_back(id);

                    if (action(rng) == 0) {
                        const Id victim = mine[std::uniform_int_distribution<std::size_t>(0, mine.size() - 1)(rng)];
                        if (auto r = book.cancel(t, victim); r.status == OrderBook::RemoveStatus::Removed) {
                            ASSERT_TRUE(r.qty.has_value());
                            log.cancelled[victim] = *r.qty;
                        }
                    }
                    if (action(rng) == 1) (void)book.depth();
                    if (action(rng) == 2) (void)book.trades();
                    if (action(rng) == 3) (void)book.find(id);
                    if (action(rng) == 4) (void)book.getHistoryOf(t);
                }
            });
    }

    const auto trades = book.trades();
    ASSERT_FALSE(trades.empty()) << "prices overlap, so there must be trades";

    for (int t = 0; t < THREADS; ++t) {
        long long placedBuy = 0, placedSell = 0;
        for (const auto& [id, p] : logs[t].placed)
            (p.first == BUY ? placedBuy : placedSell) += p.second;

        long long cancelledBuy = 0, cancelledSell = 0;
        for (const auto& [id, q] : logs[t].cancelled)
            (logs[t].placed.at(id).first == BUY ? cancelledBuy : cancelledSell) += q;

        long long tradedBuy = 0, tradedSell = 0;
        for (const auto& tr : trades) {
            if (tr.buyer == t) tradedBuy += tr.qty;
            if (tr.seller == t) tradedSell += tr.qty;
        }

        long long restingBuy = 0, restingSell = 0;
        for (const auto& o : book.getOrdersOf(t))
            (o.getSide() == BUY ? restingBuy : restingSell) += o.getQuantity();

        EXPECT_EQ(placedBuy, tradedBuy + restingBuy + cancelledBuy) << "client " << t << " BUY";
        EXPECT_EQ(placedSell, tradedSell + restingSell + cancelledSell) << "client " << t << " SELL";
    }
}

TEST(Stress, NoSelfTradesAndBookNotCrossed) {
    OrderBook book;
    {
        std::vector<std::jthread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&book, t] {
                std::mt19937 rng(static_cast<unsigned>(t) + 42u);
                std::uniform_int_distribution<int> side(0, 1), qty(1, 20), price(95, 105);
                for (int i = 0; i < ORDERS_PER_THREAD; ++i) {
                    Order o{t, side(rng) ? BUY : SELL, qty(rng), price(rng)};
                    book.add(o);
                }
            });
    }

    for (const auto& tr : book.trades())
        EXPECT_NE(tr.buyer, tr.seller) << "self-trade at price " << tr.price;

    // When everything has settled, a bid >= an ask may only remain if both belong to the
    // same client (self-trade prevention). Check that for every crossing pair.
    std::vector<Order> resting;
    for (int t = 0; t < THREADS; ++t)
        for (const auto& o : book.getOrdersOf(t)) resting.push_back(o);
    for (const auto& bid : resting) {
        if (bid.getSide() != BUY) continue;
        for (const auto& ask : resting) {
            if (ask.getSide() != SELL) continue;
            if (bid.getPrice() >= ask.getPrice()) {
                EXPECT_EQ(bid.getOwner(), ask.getOwner())
                    << "crossed book: bid " << bid.getId() << "@" << bid.getPrice()
                    << " vs ask " << ask.getId() << "@" << ask.getPrice();
            }
        }
    }
}

// modify takes orders out and puts them back. If it forgets to remove the old one, the
// price levels hold more orders than get() knows about.
TEST(Stress, ModifyLeavesNoGhosts) {
    {   // With a broken modify the loop below may never end, so check one simple case first.
        OrderBook small;
        Order o{1, BUY, 5, 100};
        const Id id = small.add(o).id;
        (void)small.modify(1, id, 5, 110);
        ASSERT_TRUE(small.find(id).has_value()) << "fix the Modify tests first";
        ASSERT_EQ(small.depth().bids.size(), 1u) << "fix the Modify tests first";
    }
    OrderBook book;
    {
        std::vector<std::jthread> threads;
        for (int t = 0; t < THREADS; ++t)
            threads.emplace_back([&book, t] {
                std::mt19937 rng(static_cast<unsigned>(t) + 7u);
                std::uniform_int_distribution<int> side(0, 1), qty(1, 20), price(95, 105);
                std::vector<Id> mine;
                for (int i = 0; i < ORDERS_PER_THREAD; ++i) {
                    Order o{t, side(rng) ? BUY : SELL, qty(rng), price(rng)};
                    mine.push_back(book.add(o).id);
                    const Id target = mine[std::uniform_int_distribution<std::size_t>(0, mine.size() - 1)(rng)];
                    if (i % 10 == 0) (void)book.cancel(t, target);
                    else (void)book.modify(t, target, qty(rng), price(rng));
                }
            });
    }

    const auto d = book.depth();
    long long levelOrders = 0, levelQty = 0;
    for (const auto* levels : {&d.asks, &d.bids})
        for (const auto& l : *levels) {
            levelOrders += l.orders;
            levelQty += l.qty;
        }

    long long bookOrders = 0, bookQty = 0;
    for (const auto& [id, order] : book.get()) {
        EXPECT_EQ(id, order.getId());
        bookOrders++;
        bookQty += order.getQuantity();
    }
    EXPECT_EQ(levelOrders, bookOrders);
    EXPECT_EQ(levelQty, bookQty);
    for (const auto& tr : book.trades())
        EXPECT_NE(tr.buyer, tr.seller) << "self-trade at price " << tr.price;
}
