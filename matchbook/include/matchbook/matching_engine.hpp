#pragma once

#include <matchbook/order_book.hpp>
#include <matchbook/pool.hpp>
#include <matchbook/types.hpp>

#include <vector>

namespace matchbook {

struct Trade {
    OrderId maker_id;
    OrderId taker_id;
    Price price;
    Quantity quantity;
    Side aggressor_side;
};

// MatchingEngine is NOT thread-safe. All calls must be serialized
// by the caller (e.g. single-threaded event loop or upstream sequencer).
template <std::size_t PoolCapacity = 1'000'000>
class MatchingEngine {
  public:
    // Returns a reference to an internal trades vector, invalidated by the
    // next call to submit_order(). Caller must consume or copy before resubmitting.
    std::vector<Trade>& submit_order(Side side, Price price, Quantity qty) {
        trades_.clear();

        if (qty.is_zero()) return trades_;

        Order* aggressor = pool_.allocate();
        if (!aggressor) return trades_;  // pool exhausted, order silently dropped

        aggressor->id = id_gen_.next();
        aggressor->price = price;
        aggressor->quantity = qty;
        aggressor->remaining_qty = qty;
        aggressor->side = side;
        aggressor->type = OrderType::Limit;
        aggressor->tif = TimeInForce::GTC;

        match(aggressor);

        if (!aggressor->remaining_qty.is_zero()) {
            book_.add_order(aggressor);
        } else {
            pool_.deallocate(aggressor);
        }

        return trades_;
    }

    bool cancel_order(OrderId id) {
        Order* order = book_.cancel_order(id);
        if (!order) return false;
        pool_.deallocate(order);
        return true;
    }

    const OrderBook& book() const { return book_; }
    OrderBook& book() { return book_; }

  private:
    void match(Order* aggressor) {
        if (aggressor->side == Side::Bid) {
            match_side<Side::Bid>(aggressor);
        } else {
            match_side<Side::Ask>(aggressor);
        }
    }

    template <Side aggressor_side>
    void match_side(Order* aggressor) {
        while (!aggressor->remaining_qty.is_zero()) {
            PriceLevel* level;
            if constexpr (aggressor_side == Side::Bid) {
                level = book_.best_ask_level();
                if (!level || level->price > aggressor->price) break;
            } else {
                level = book_.best_bid_level();
                if (!level || level->price < aggressor->price) break;
            }

            Price fill_price = level->price;
            match_at_level(aggressor, level);

            if (level->is_empty()) {
                if constexpr (aggressor_side == Side::Bid)
                    book_.erase_ask_level(fill_price);
                else
                    book_.erase_bid_level(fill_price);
            }
        }
    }

    void match_at_level(Order* aggressor, PriceLevel* level) {
        while (!aggressor->remaining_qty.is_zero() && !level->is_empty()) {
            Order* resting = level->head;
            Quantity fill_qty = min(aggressor->remaining_qty, resting->remaining_qty);

            aggressor->remaining_qty -= fill_qty;
            resting->remaining_qty -= fill_qty;
            level->total_qty -= fill_qty;

            trades_.push_back(
                Trade{resting->id, aggressor->id, level->price, fill_qty, aggressor->side});

            if (resting->remaining_qty.is_zero()) {
                level->pop_front();
                book_.remove_order_from_map(resting->id);
                pool_.deallocate(resting);
            }
        }
    }

    ObjectPool<Order, PoolCapacity> pool_;
    OrderBook book_;
    OrderIdGenerator id_gen_;
    std::vector<Trade> trades_;
};

}  // namespace matchbook
