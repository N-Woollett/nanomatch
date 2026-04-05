#include <matchbook/matching_engine.hpp>

#include <random>

#include <gtest/gtest.h>

using namespace matchbook;

class MatchingEngineTest : public ::testing::Test {
  protected:
    MatchingEngine<16384> engine;
};

// T1.6.1: Exact match — buy 100 @ $50 meets sell 100 @ $50 → one trade, book empty
TEST_F(MatchingEngineTest, ExactMatch) {
    engine.submit_order(Side::Ask, Price{50}, Quantity{100});
    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{100});

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, Price{50});
    EXPECT_EQ(trades[0].quantity, Quantity{100});
    EXPECT_EQ(trades[0].aggressor_side, Side::Bid);
    EXPECT_TRUE(engine.book().is_empty());
}

// T1.6.2: Partial fill (aggressive larger) — sell 50 @ $50, buy 100 @ $50 → trade 50, buy 50 rests
TEST_F(MatchingEngineTest, PartialFillAggressorLarger) {
    engine.submit_order(Side::Ask, Price{50}, Quantity{50});
    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{100});

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, Quantity{50});
    EXPECT_EQ(engine.book().get_best_bid(), Price{50});
    EXPECT_EQ(engine.book().get_best_ask(), std::nullopt);
    EXPECT_EQ(engine.book().order_count(), 1u);
}

// T1.6.3: Partial fill (resting larger) — sell 100 @ $50, buy 50 @ $50 → trade 50, sell 50 remains
TEST_F(MatchingEngineTest, PartialFillRestingLarger) {
    engine.submit_order(Side::Ask, Price{50}, Quantity{100});
    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{50});

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, Quantity{50});
    EXPECT_EQ(engine.book().get_best_ask(), Price{50});
    EXPECT_EQ(engine.book().get_best_bid(), std::nullopt);
    EXPECT_EQ(engine.book().order_count(), 1u);
}

// T1.6.4: Multi-level walk — sells: 30@$50, 50@$51, 100@$52. Buy 100@$52.
// Trades: 30@$50, 50@$51, 20@$52. Remaining sell 80@$52.
TEST_F(MatchingEngineTest, MultiLevelWalk) {
    engine.submit_order(Side::Ask, Price{50}, Quantity{30});
    engine.submit_order(Side::Ask, Price{51}, Quantity{50});
    engine.submit_order(Side::Ask, Price{52}, Quantity{100});

    auto& trades = engine.submit_order(Side::Bid, Price{52}, Quantity{100});

    ASSERT_EQ(trades.size(), 3u);

    EXPECT_EQ(trades[0].price, Price{50});
    EXPECT_EQ(trades[0].quantity, Quantity{30});

    EXPECT_EQ(trades[1].price, Price{51});
    EXPECT_EQ(trades[1].quantity, Quantity{50});

    EXPECT_EQ(trades[2].price, Price{52});
    EXPECT_EQ(trades[2].quantity, Quantity{20});

    // Remaining: sell 80 @ $52
    EXPECT_EQ(engine.book().get_best_ask(), Price{52});
    EXPECT_EQ(engine.book().get_best_bid(), std::nullopt);
    EXPECT_EQ(engine.book().order_count(), 1u);
}

// T1.6.5: FIFO priority — two sells at $50: A(50, T1), B(50, T2). Buy 70@$50.
// A fully fills (50), B partially fills (20). Remaining B = 30.
TEST_F(MatchingEngineTest, FifoPriority) {
    auto& trades_a = engine.submit_order(Side::Ask, Price{50}, Quantity{50});
    ASSERT_TRUE(trades_a.empty());
    auto& trades_b = engine.submit_order(Side::Ask, Price{50}, Quantity{50});
    ASSERT_TRUE(trades_b.empty());

    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{70});

    ASSERT_EQ(trades.size(), 2u);

    // First trade fills A completely
    EXPECT_EQ(trades[0].quantity, Quantity{50});
    // Second trade partially fills B
    EXPECT_EQ(trades[1].quantity, Quantity{20});

    // B remains with 30
    EXPECT_EQ(engine.book().order_count(), 1u);
    EXPECT_EQ(engine.book().get_best_ask(), Price{50});
}

// T1.6.6: No match — sell 100 @ $52, buy 100 @ $50. Both rest, no trades.
TEST_F(MatchingEngineTest, NoMatch) {
    engine.submit_order(Side::Ask, Price{52}, Quantity{100});
    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{100});

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(engine.book().order_count(), 2u);
    EXPECT_EQ(engine.book().get_best_bid(), Price{50});
    EXPECT_EQ(engine.book().get_best_ask(), Price{52});
}

// T1.6.7a: Cancel order — returns true on success, false on unknown ID
TEST_F(MatchingEngineTest, CancelOrder) {
    engine.submit_order(Side::Ask, Price{50}, Quantity{100});
    // Order ID 1 should exist
    EXPECT_TRUE(engine.cancel_order(OrderId{1}));
    EXPECT_TRUE(engine.book().is_empty());
    // Cancelling again should return false
    EXPECT_FALSE(engine.cancel_order(OrderId{1}));
    // Unknown ID should return false
    EXPECT_FALSE(engine.cancel_order(OrderId{999}));
}

// T1.6.7b: Zero-quantity order rejected — no pool slot consumed, no book entry
TEST_F(MatchingEngineTest, ZeroQuantityRejected) {
    auto& trades = engine.submit_order(Side::Bid, Price{50}, Quantity{0});
    EXPECT_TRUE(trades.empty());
    EXPECT_TRUE(engine.book().is_empty());
    EXPECT_EQ(engine.book().order_count(), 0u);
}

// T1.6.8: Self-consistency — 10,000 random orders, verify_integrity() after each
TEST_F(MatchingEngineTest, SelfConsistency) {
    MatchingEngine<32768> eng;
    std::mt19937 rng{42};

    for (int i = 0; i < 10000; ++i) {
        Side side = (rng() % 2 == 0) ? Side::Bid : Side::Ask;
        int32_t price = static_cast<int32_t>(90 + rng() % 20);
        uint32_t qty = (rng() % 100) + 1;

        eng.submit_order(side, Price{price}, Quantity{qty});
        ASSERT_TRUE(eng.book().verify_integrity()) << "Integrity failed at order " << i;
    }
}

// T1.6.8: Quantity conservation — total_traded + total_resting == total_submitted
TEST_F(MatchingEngineTest, QuantityConservation) {
    MatchingEngine<32768> eng;
    std::mt19937 rng{99};

    uint64_t total_submitted = 0;
    uint64_t total_traded = 0;

    for (int i = 0; i < 10000; ++i) {
        Side side = (rng() % 2 == 0) ? Side::Bid : Side::Ask;
        int32_t price = static_cast<int32_t>(90 + rng() % 20);
        uint32_t qty = (rng() % 100) + 1;

        total_submitted += qty;
        auto& trades = eng.submit_order(side, Price{price}, Quantity{qty});
        for (const auto& t : trades) {
            total_traded += t.quantity.value;
        }
    }

    // Sum resting quantities
    uint64_t total_resting = 0;
    for (const auto& [id, order] : eng.book().orders()) {
        total_resting += order->remaining_qty.value;
    }

    // Each trade of qty Q consumes Q from both maker and taker
    EXPECT_EQ(total_submitted, 2 * total_traded + total_resting);
}
