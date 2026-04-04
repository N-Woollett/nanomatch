#include <matchbook/types.hpp>

#include <cstring>

#include <gtest/gtest.h>

using namespace matchbook;

// T1.2.1: Compile-time assertions all pass
// These are enforced in types.hpp via static_assert. If the header compiles, they pass.
TEST(Types, CompileTimeAssertions) {
    // Re-verify at test level for documentation
    static_assert(sizeof(Order) <= 64, "Order must fit in one cache line");
    static_assert(alignof(Order) == 64, "Order must be cache-line aligned");
    static_assert(std::is_trivially_copyable_v<Order>, "Order must be trivially copyable");
    SUCCEED();
}

// T1.2.2: Price comparison operators work correctly
TEST(Types, PriceComparisons) {
    constexpr Price p100{100};
    constexpr Price p200{200};
    constexpr Price p100b{100};

    // Equality
    EXPECT_EQ(p100, p100b);
    EXPECT_NE(p100, p200);

    // Ordering: higher price > lower price
    EXPECT_GT(p200, p100);
    EXPECT_LT(p100, p200);
    EXPECT_GE(p200, p100);
    EXPECT_GE(p100, p100b);
    EXPECT_LE(p100, p200);
    EXPECT_LE(p100, p100b);

    // Bid ordering: higher is better (natural comparison works)
    Price best_bid{105};
    Price worse_bid{100};
    EXPECT_GT(best_bid, worse_bid);

    // Ask ordering: lower is better (natural comparison works)
    Price best_ask{100};
    Price worse_ask{105};
    EXPECT_LT(best_ask, worse_ask);

    // Subtraction yields tick difference (int32_t), not Price
    int32_t diff = p200 - p100;
    EXPECT_EQ(diff, 100);

    int32_t neg_diff = p100 - p200;
    EXPECT_EQ(neg_diff, -100);
}

// T1.2.2 supplement: Price::from_double
TEST(Types, PriceFromDouble) {
    // $103.23 with tick size of 100 (cents)
    Price p = Price::from_double(103.23, 100);
    EXPECT_EQ(p.ticks, 10323);

    // $50.00 with tick size of 100
    Price p2 = Price::from_double(50.0, 100);
    EXPECT_EQ(p2.ticks, 5000);
}

// T1.2.3: OrderId generator produces monotonically increasing values across 1M calls
TEST(Types, OrderIdGeneratorMonotonic) {
    OrderIdGenerator gen;
    OrderId prev = gen.next();
    EXPECT_EQ(prev.value, 1u);

    constexpr int kIterations = 1'000'000;
    for (int i = 1; i < kIterations; ++i) {
        OrderId curr = gen.next();
        EXPECT_GT(curr.value, prev.value);
        prev = curr;
    }
    EXPECT_EQ(prev.value, static_cast<uint64_t>(kIterations));
}

// T1.2.4: Side enum correctly round-trips through uint8_t cast
TEST(Types, SideRoundTrip) {
    // Bid -> uint8_t -> Side
    auto bid_val = static_cast<uint8_t>(Side::Bid);
    EXPECT_EQ(bid_val, 0u);
    EXPECT_EQ(static_cast<Side>(bid_val), Side::Bid);

    // Ask -> uint8_t -> Side
    auto ask_val = static_cast<uint8_t>(Side::Ask);
    EXPECT_EQ(ask_val, 1u);
    EXPECT_EQ(static_cast<Side>(ask_val), Side::Ask);
}

// T1.2.5: Order default construction zero-initialises all fields
TEST(Types, OrderDefaultZeroInit) {
    Order order{};

    EXPECT_EQ(order.price, Price{0});
    EXPECT_EQ(order.remaining_qty, Quantity{0});
    EXPECT_EQ(order.quantity, Quantity{0});
    EXPECT_EQ(order.side, Side::Bid);  // 0 == Bid
    EXPECT_EQ(order.type, OrderType::Limit);  // 0 == Limit
    EXPECT_EQ(order.tif, TimeInForce::GTC);  // 0 == GTC
    EXPECT_EQ(order.id, OrderId{0});
    EXPECT_EQ(order.timestamp, 0u);
    EXPECT_EQ(order.prev, nullptr);
    EXPECT_EQ(order.next, nullptr);
}

// Quantity arithmetic
TEST(Types, QuantityArithmetic) {
    constexpr Quantity q100{100};
    constexpr Quantity q50{50};

    EXPECT_EQ(q100 + q50, Quantity{150});
    EXPECT_EQ(q100 - q50, Quantity{50});
    EXPECT_GT(q100, q50);
    EXPECT_LT(q50, q100);

    Quantity q = q100;
    q += Quantity{10};
    EXPECT_EQ(q, Quantity{110});
    q -= Quantity{30};
    EXPECT_EQ(q, Quantity{80});
}
