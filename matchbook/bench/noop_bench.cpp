#include <matchbook/matching_engine.hpp>

#include <random>

#include <benchmark/benchmark.h>

using namespace matchbook;

// 1. Add 1M random limit orders to an empty book (measures add throughput)
static void BM_AddOrders(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        MatchingEngine<1'100'000> engine;
        std::mt19937 rng{42};
        state.ResumeTiming();

        for (int i = 0; i < 1'000'000; ++i) {
            Side side = (i % 2 == 0) ? Side::Bid : Side::Ask;
            // Wide spread so no matching occurs
            int32_t price = (side == Side::Bid) ? static_cast<int32_t>(50 + rng() % 50)
                                                : static_cast<int32_t>(200 + rng() % 50);
            engine.submit_order(side, Price{price}, Quantity{static_cast<uint32_t>(rng() % 100 + 1)});
        }
    }
    state.SetItemsProcessed(state.iterations() * 1'000'000);
}
BENCHMARK(BM_AddOrders)->Unit(benchmark::kMillisecond);

// 2. Cancel 1M orders by ID (measures cancel throughput)
static void BM_CancelOrders(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        MatchingEngine<1'100'000> engine;
        std::mt19937 rng{42};
        std::vector<OrderId> ids;
        ids.reserve(1'000'000);

        for (int i = 0; i < 1'000'000; ++i) {
            Side side = (i % 2 == 0) ? Side::Bid : Side::Ask;
            int32_t price = (side == Side::Bid) ? static_cast<int32_t>(50 + rng() % 50)
                                                : static_cast<int32_t>(200 + rng() % 50);
            engine.submit_order(side, Price{price}, Quantity{static_cast<uint32_t>(rng() % 100 + 1)});
            ids.push_back(OrderId{static_cast<uint64_t>(i + 1)});
        }
        std::shuffle(ids.begin(), ids.end(), rng);
        state.ResumeTiming();

        for (auto id : ids) {
            engine.cancel_order(id);
        }
    }
    state.SetItemsProcessed(state.iterations() * 1'000'000);
}
BENCHMARK(BM_CancelOrders)->Unit(benchmark::kMillisecond);

// 3. Single-level matching: 500K resting, 500K aggressive each matching 1 level
static void BM_SingleLevelMatch(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        MatchingEngine<1'100'000> engine;
        // Place 500K resting asks at price 100
        for (int i = 0; i < 500'000; ++i) {
            engine.submit_order(Side::Ask, Price{100}, Quantity{1});
        }
        state.ResumeTiming();

        // 500K aggressive buys that each match one resting order
        for (int i = 0; i < 500'000; ++i) {
            engine.submit_order(Side::Bid, Price{100}, Quantity{1});
        }
    }
    state.SetItemsProcessed(state.iterations() * 500'000);
}
BENCHMARK(BM_SingleLevelMatch)->Unit(benchmark::kMillisecond);

// 4. Multi-level matching: 100 levels of 100 orders, aggressive walks 5 levels
static void BM_MultiLevelMatch(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        MatchingEngine<1'100'000> engine;
        // 100 price levels, 100 orders each (qty 1)
        for (int lvl = 0; lvl < 100; ++lvl) {
            for (int i = 0; i < 100; ++i) {
                engine.submit_order(Side::Ask, Price{static_cast<int32_t>(100 + lvl)}, Quantity{1});
            }
        }
        state.ResumeTiming();

        // Aggressive buys that walk 5 levels (500 qty across 5 price levels)
        int iters = 0;
        for (int32_t base = 104; base < 200 && iters < 1000; base += 5, ++iters) {
            engine.submit_order(Side::Bid, Price{base}, Quantity{500});
        }
        benchmark::DoNotOptimize(iters);
    }
    state.SetItemsProcessed(state.iterations() * 1000);
}
BENCHMARK(BM_MultiLevelMatch)->Unit(benchmark::kMillisecond);

// 5. Mixed workload: 40% add, 30% cancel, 30% aggressive
static void BM_MixedWorkload(benchmark::State& state) {
    for (auto _ : state) {
        state.PauseTiming();
        MatchingEngine<1'100'000> engine;
        std::mt19937 rng{42};
        std::vector<OrderId> live_ids;
        live_ids.reserve(100'000);
        // Seed with some orders
        for (int i = 0; i < 1000; ++i) {
            Side side = (i % 2 == 0) ? Side::Bid : Side::Ask;
            int32_t price = (side == Side::Bid) ? static_cast<int32_t>(90 + rng() % 10)
                                                : static_cast<int32_t>(110 + rng() % 10);
            engine.submit_order(side, Price{price}, Quantity{static_cast<uint32_t>(rng() % 100 + 1)});
            live_ids.push_back(OrderId{static_cast<uint64_t>(i + 1)});
        }
        uint64_t next_id = 1001;
        state.ResumeTiming();

        constexpr int N = 1'000'000;
        for (int i = 0; i < N; ++i) {
            uint32_t r = rng() % 100;
            if (r < 40) {
                // Add (passive)
                Side side = (rng() % 2 == 0) ? Side::Bid : Side::Ask;
                int32_t price = (side == Side::Bid) ? static_cast<int32_t>(90 + rng() % 10)
                                                    : static_cast<int32_t>(110 + rng() % 10);
                engine.submit_order(side, Price{price}, Quantity{static_cast<uint32_t>(rng() % 100 + 1)});
                live_ids.push_back(OrderId{next_id++});
            } else if (r < 70 && !live_ids.empty()) {
                // Cancel
                std::size_t idx = rng() % live_ids.size();
                engine.cancel_order(live_ids[idx]);
                live_ids[idx] = live_ids.back();
                live_ids.pop_back();
            } else {
                // Aggressive (crossing the spread)
                Side side = (rng() % 2 == 0) ? Side::Bid : Side::Ask;
                int32_t price = (side == Side::Bid) ? static_cast<int32_t>(115 + rng() % 5)
                                                    : static_cast<int32_t>(85 + rng() % 5);
                engine.submit_order(side, Price{price}, Quantity{static_cast<uint32_t>(rng() % 50 + 1)});
                next_id++;
            }
        }
    }
    state.SetItemsProcessed(state.iterations() * 1'000'000);
}
BENCHMARK(BM_MixedWorkload)->Unit(benchmark::kMillisecond);
