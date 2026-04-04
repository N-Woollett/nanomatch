#include <matchbook/pool.hpp>
#include <matchbook/types.hpp>

#include <algorithm>
#include <random>
#include <vector>

#include <gtest/gtest.h>

using namespace matchbook;

// T1.3.1: Allocate pool capacity objects, verify all non-null and unique
TEST(Pool, AllocateFullCapacity) {
    constexpr std::size_t N = 1024;
    ObjectPool<Order, N> pool;

    std::vector<Order*> ptrs;
    ptrs.reserve(N);
    for (std::size_t i = 0; i < N; ++i) {
        Order* p = pool.allocate();
        ASSERT_NE(p, nullptr) << "Allocation " << i << " returned nullptr";
        ptrs.push_back(p);
    }

    // Verify uniqueness
    std::sort(ptrs.begin(), ptrs.end());
    auto it = std::unique(ptrs.begin(), ptrs.end());
    EXPECT_EQ(it, ptrs.end()) << "Duplicate pointers found";

    for (Order* p : ptrs) pool.deallocate(p);
}

// T1.3.2: Allocate one more, verify nullptr
TEST(Pool, AllocateBeyondCapacity) {
    constexpr std::size_t N = 4;
    ObjectPool<Order, N> pool;

    for (std::size_t i = 0; i < N; ++i) {
        ASSERT_NE(pool.allocate(), nullptr);
    }
    EXPECT_EQ(pool.allocate(), nullptr);
}

// T1.3.3: Deallocate all, re-allocate all, verify success (pool recycles correctly)
TEST(Pool, DeallocateAndReallocate) {
    constexpr std::size_t N = 256;
    ObjectPool<Order, N> pool;

    std::vector<Order*> ptrs;
    ptrs.reserve(N);
    for (std::size_t i = 0; i < N; ++i) {
        ptrs.push_back(pool.allocate());
    }

    for (Order* p : ptrs) pool.deallocate(p);
    ptrs.clear();

    // Re-allocate all — should succeed
    for (std::size_t i = 0; i < N; ++i) {
        Order* p = pool.allocate();
        ASSERT_NE(p, nullptr) << "Re-allocation " << i << " returned nullptr";
        ptrs.push_back(p);
    }
    EXPECT_EQ(pool.allocate(), nullptr);

    for (Order* p : ptrs) pool.deallocate(p);
}

// T1.3.4: Allocate and deallocate in random order, verify no corruption
TEST(Pool, RandomAllocDeallocPattern) {
    constexpr std::size_t N = 512;
    ObjectPool<Order, N> pool;

    std::mt19937 rng{42};
    std::vector<Order*> active;
    active.reserve(N);

    // Mixed alloc/dealloc pattern simulating real cancellation patterns
    for (int round = 0; round < 5; ++round) {
        // Allocate a batch
        std::size_t batch = N / 4;
        for (std::size_t i = 0; i < batch && active.size() < N; ++i) {
            Order* p = pool.allocate();
            if (p) active.push_back(p);
        }

        // Deallocate random subset
        std::shuffle(active.begin(), active.end(), rng);
        std::size_t to_free = active.size() / 2;
        for (std::size_t i = 0; i < to_free; ++i) {
            pool.deallocate(active.back());
            active.pop_back();
        }
    }

    // Drain remaining
    for (Order* p : active) pool.deallocate(p);
    active.clear();

    // Should be able to re-allocate full pool
    for (std::size_t i = 0; i < N; ++i) {
        Order* p = pool.allocate();
        ASSERT_NE(p, nullptr) << "Post-random re-allocation " << i << " failed";
        active.push_back(p);
    }

    for (Order* p : active) pool.deallocate(p);
}

// T1.3.5: Run under ASan — no memory errors (this test simply exercises the pool;
// ASan detects issues at runtime when built with -fsanitize=address)
TEST(Pool, AsanClean) {
    ObjectPool<Order, 64> pool;

    Order* a = pool.allocate();
    ASSERT_NE(a, nullptr);
    a->price = Price{100};
    a->remaining_qty = Quantity{50};
    a->side = Side::Bid;

    Order* b = pool.allocate();
    ASSERT_NE(b, nullptr);
    b->price = Price{200};

    pool.deallocate(a);
    pool.deallocate(b);

    // Re-use slots
    Order* c = pool.allocate();
    ASSERT_NE(c, nullptr);
    c->price = Price{300};
    pool.deallocate(c);
}
