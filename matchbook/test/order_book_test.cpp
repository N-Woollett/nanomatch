#include <matchbook/order_book.hpp>
#include <matchbook/pool.hpp>

#include <random>
#include <vector>

#include <gtest/gtest.h>

using namespace matchbook;

class OrderBookTest : public ::testing::Test {
  protected:
    ObjectPool<Order, 16384> pool;
    OrderBook book;
    OrderIdGenerator id_gen;

    Order* make_bid(int32_t price_ticks, uint32_t qty) {
        Order* o = pool.allocate();
        o->id = id_gen.next();
        o->price = Price{price_ticks};
        o->remaining_qty = Quantity{qty};
        o->quantity = Quantity{qty};
        o->side = Side::Bid;
        return o;
    }

    Order* make_ask(int32_t price_ticks, uint32_t qty) {
        Order* o = pool.allocate();
        o->id = id_gen.next();
        o->price = Price{price_ticks};
        o->remaining_qty = Quantity{qty};
        o->quantity = Quantity{qty};
        o->side = Side::Ask;
        return o;
    }
};

// T1.5.1: Add 5 bids at different prices, verify get_best_bid() returns the highest
TEST_F(OrderBookTest, BestBidHighest) {
    int32_t prices[] = {100, 103, 101, 105, 102};
    std::vector<Order*> orders;
    for (int32_t p : prices) {
        Order* o = make_bid(p, 10);
        book.add_order(o);
        orders.push_back(o);
    }
    EXPECT_EQ(book.get_best_bid(), Price{105});

    for (Order* o : orders) pool.deallocate(book.cancel_order(o->id));
}

// T1.5.2: Add 5 asks at different prices, verify get_best_ask() returns the lowest
TEST_F(OrderBookTest, BestAskLowest) {
    int32_t prices[] = {105, 102, 103, 101, 104};
    std::vector<Order*> orders;
    for (int32_t p : prices) {
        Order* o = make_ask(p, 10);
        book.add_order(o);
        orders.push_back(o);
    }
    EXPECT_EQ(book.get_best_ask(), Price{101});

    for (Order* o : orders) pool.deallocate(book.cancel_order(o->id));
}

// T1.5.3: Cancel best bid, verify BBO updates to second-best
TEST_F(OrderBookTest, CancelBestBidUpdates) {
    Order* o1 = make_bid(100, 10);
    Order* o2 = make_bid(105, 10);
    Order* o3 = make_bid(103, 10);
    book.add_order(o1);
    book.add_order(o2);
    book.add_order(o3);

    EXPECT_EQ(book.get_best_bid(), Price{105});

    pool.deallocate(book.cancel_order(o2->id));
    EXPECT_EQ(book.get_best_bid(), Price{103});

    pool.deallocate(book.cancel_order(o3->id));
    pool.deallocate(book.cancel_order(o1->id));
}

// T1.5.4: Cancel all orders, verify book is empty and BBO returns std::nullopt
TEST_F(OrderBookTest, CancelAllEmpty) {
    Order* b1 = make_bid(100, 10);
    Order* a1 = make_ask(105, 10);
    book.add_order(b1);
    book.add_order(a1);

    pool.deallocate(book.cancel_order(b1->id));
    pool.deallocate(book.cancel_order(a1->id));

    EXPECT_EQ(book.get_best_bid(), std::nullopt);
    EXPECT_EQ(book.get_best_ask(), std::nullopt);
    EXPECT_TRUE(book.is_empty());
}

// T1.5.5: Add 3 orders at the same price, cancel the middle one, verify FIFO order
TEST_F(OrderBookTest, CancelMiddleSamePrice) {
    Order* a = make_bid(100, 10);
    Order* b = make_bid(100, 20);
    Order* c = make_bid(100, 30);
    book.add_order(a);
    book.add_order(b);
    book.add_order(c);

    OrderId a_id = a->id;
    OrderId c_id = c->id;

    pool.deallocate(book.cancel_order(b->id));

    EXPECT_EQ(book.order_count(), 2u);

    // Verify FIFO: a then c
    Order* first = book.cancel_order(a_id);
    EXPECT_EQ(first->id, a_id);
    Order* second = book.cancel_order(c_id);
    EXPECT_EQ(second->id, c_id);

    pool.deallocate(first);
    pool.deallocate(second);
}

// T1.5.6: Add 10,000 orders at random prices, cancel all by ID, verify empty
TEST_F(OrderBookTest, MassAddCancel) {
    std::mt19937 rng{42};
    std::vector<OrderId> ids;
    ids.reserve(10000);

    for (int i = 0; i < 10000; ++i) {
        int32_t price = static_cast<int32_t>(100 + rng() % 200);
        bool is_bid = (rng() % 2 == 0);
        Order* o = is_bid ? make_bid(price, 10) : make_ask(price + 500, 10);
        book.add_order(o);
        ids.push_back(o->id);
    }

    EXPECT_EQ(book.order_count(), 10000u);

    // Shuffle cancel order
    std::shuffle(ids.begin(), ids.end(), rng);
    for (OrderId id : ids) {
        Order* o = book.cancel_order(id);
        ASSERT_NE(o, nullptr);
        pool.deallocate(o);
    }

    EXPECT_TRUE(book.is_empty());
    EXPECT_EQ(book.bid_level_count(), 0u);
    EXPECT_EQ(book.ask_level_count(), 0u);
}

// T1.5.7: Invariant check via verify_integrity() after 1000 random operations
TEST_F(OrderBookTest, IntegrityRandom) {
    std::mt19937 rng{123};
    std::vector<OrderId> live_ids;

    for (int i = 0; i < 1000; ++i) {
        bool do_add = live_ids.empty() || (rng() % 3 != 0);

        if (do_add) {
            int32_t price = static_cast<int32_t>(100 + rng() % 50);
            bool is_bid = (rng() % 2 == 0);
            Order* o = is_bid ? make_bid(price, rng() % 100 + 1)
                              : make_ask(price + 200, rng() % 100 + 1);
            book.add_order(o);
            live_ids.push_back(o->id);
        } else {
            std::size_t idx = rng() % live_ids.size();
            Order* o = book.cancel_order(live_ids[idx]);
            ASSERT_NE(o, nullptr);
            pool.deallocate(o);
            live_ids[idx] = live_ids.back();
            live_ids.pop_back();
        }

        ASSERT_TRUE(book.verify_integrity()) << "Integrity failed at operation " << i;
    }

    // Cleanup
    for (OrderId id : live_ids) {
        pool.deallocate(book.cancel_order(id));
    }
}
