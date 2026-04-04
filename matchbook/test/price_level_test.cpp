#include <matchbook/pool.hpp>
#include <matchbook/price_level.hpp>

#include <random>
#include <vector>

#include <gtest/gtest.h>

using namespace matchbook;

class PriceLevelTest : public ::testing::Test {
  protected:
    ObjectPool<Order, 1024> pool;

    Order* make_order(uint64_t id, uint32_t qty) {
        Order* o = pool.allocate();
        o->id = OrderId{id};
        o->remaining_qty = Quantity{qty};
        return o;
    }

    void return_order(Order* o) { pool.deallocate(o); }
};

// T1.4.1: Push N orders, pop N orders, verify FIFO ordering by OrderId
TEST_F(PriceLevelTest, FifoPushPop) {
    PriceLevel level;
    constexpr int N = 1000;

    for (int i = 0; i < N; ++i) {
        level.push_back(make_order(static_cast<uint64_t>(i), 10));
    }
    EXPECT_EQ(level.order_count, static_cast<uint32_t>(N));

    for (int i = 0; i < N; ++i) {
        Order* o = level.pop_front();
        ASSERT_NE(o, nullptr);
        EXPECT_EQ(o->id.value, static_cast<uint64_t>(i));
        return_order(o);
    }
    EXPECT_TRUE(level.is_empty());
}

// T1.4.2: Push 3 orders [A, B, C], remove B, verify pop order is [A, C]
TEST_F(PriceLevelTest, RemoveMiddle) {
    PriceLevel level;
    Order* a = make_order(1, 10);
    Order* b = make_order(2, 20);
    Order* c = make_order(3, 30);

    level.push_back(a);
    level.push_back(b);
    level.push_back(c);

    level.remove(b);
    return_order(b);

    EXPECT_EQ(level.order_count, 2u);
    Order* first = level.pop_front();
    EXPECT_EQ(first->id.value, 1u);
    Order* second = level.pop_front();
    EXPECT_EQ(second->id.value, 3u);
    EXPECT_TRUE(level.is_empty());

    return_order(first);
    return_order(second);
}

// T1.4.3: Push 3 orders, remove head (A), verify pop order is [B, C]
TEST_F(PriceLevelTest, RemoveHead) {
    PriceLevel level;
    Order* a = make_order(1, 10);
    Order* b = make_order(2, 20);
    Order* c = make_order(3, 30);

    level.push_back(a);
    level.push_back(b);
    level.push_back(c);

    level.remove(a);
    return_order(a);

    Order* first = level.pop_front();
    EXPECT_EQ(first->id.value, 2u);
    Order* second = level.pop_front();
    EXPECT_EQ(second->id.value, 3u);
    EXPECT_TRUE(level.is_empty());

    return_order(first);
    return_order(second);
}

// T1.4.4: Push 3 orders, remove tail (C), verify pop order is [A, B]
TEST_F(PriceLevelTest, RemoveTail) {
    PriceLevel level;
    Order* a = make_order(1, 10);
    Order* b = make_order(2, 20);
    Order* c = make_order(3, 30);

    level.push_back(a);
    level.push_back(b);
    level.push_back(c);

    level.remove(c);
    return_order(c);

    Order* first = level.pop_front();
    EXPECT_EQ(first->id.value, 1u);
    Order* second = level.pop_front();
    EXPECT_EQ(second->id.value, 2u);
    EXPECT_TRUE(level.is_empty());

    return_order(first);
    return_order(second);
}

// T1.4.5: Verify total_qty equals sum of all remaining orders after every operation
TEST_F(PriceLevelTest, TotalQtyConsistency) {
    PriceLevel level;
    std::mt19937 rng{42};
    std::vector<Order*> active;

    for (int i = 0; i < 100; ++i) {
        uint32_t qty = (rng() % 100) + 1;
        Order* o = make_order(static_cast<uint64_t>(i), qty);
        level.push_back(o);
        active.push_back(o);

        // Verify total_qty
        uint32_t expected = 0;
        for (Order* a : active) expected += a->remaining_qty.value;
        EXPECT_EQ(level.total_qty.value, expected);
        EXPECT_EQ(level.order_count, static_cast<uint32_t>(active.size()));

        // Occasionally remove a random order
        if (active.size() > 3 && rng() % 3 == 0) {
            std::size_t idx = rng() % active.size();
            Order* victim = active[idx];
            level.remove(victim);
            active.erase(active.begin() + static_cast<long>(idx));
            return_order(victim);

            expected = 0;
            for (Order* a : active) expected += a->remaining_qty.value;
            EXPECT_EQ(level.total_qty.value, expected);
            EXPECT_EQ(level.order_count, static_cast<uint32_t>(active.size()));
        }
    }

    for (Order* o : active) {
        level.remove(o);
        return_order(o);
    }
}

// T1.4.6: Verify is_empty() is true when last order is removed
TEST_F(PriceLevelTest, IsEmptyAfterLastRemove) {
    PriceLevel level;
    Order* a = make_order(1, 10);
    level.push_back(a);
    EXPECT_FALSE(level.is_empty());

    level.remove(a);
    EXPECT_TRUE(level.is_empty());
    EXPECT_EQ(level.order_count, 0u);
    EXPECT_EQ(level.total_qty.value, 0u);

    return_order(a);
}

// T1.4.7: ASan/UBSan clean on all of the above (implicit — runs under debug build)
