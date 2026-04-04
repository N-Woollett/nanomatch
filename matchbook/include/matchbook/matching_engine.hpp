#pragma once

#include <matchbook/order_book.hpp>
#include <matchbook/pool.hpp>
#include <matchbook/types.hpp>

#include <algorithm>
#include <vector>

namespace matchbook {

struct Trade {
    OrderId maker_id;
    OrderId taker_id;
    Price price;
    Quantity quantity;
    Side aggressor_side;
};

template <std::size_t PoolCapacity = 1'000'000>
class MatchingEngine {
  public:
    std::vector<Trade>& submit_order(Side side, Price price, Quantity qty) {
        trades_.clear();

        Order* aggressor = pool_.allocate();
        if (!aggressor) return trades_;

        aggressor->id = id_gen_.next();
        aggressor->price = price;
        aggressor->quantity = qty;
        aggressor->remaining_qty = qty;
        aggressor->side = side;
        aggressor->type = OrderType::Limit;
        aggressor->tif = TimeInForce::GTC;

        match(aggressor);

        if (aggressor->remaining_qty.value > 0) {
            book_.add_order(aggressor);
        } else {
            pool_.deallocate(aggressor);
        }

        return trades_;
    }

    Order* cancel_order(OrderId id) {
        Order* order = book_.cancel_order(id);
        if (order) pool_.deallocate(order);
        return order;
    }

    const OrderBook& book() const { return book_; }
    OrderBook& book() { return book_; }

  private:
    void match(Order* aggressor) {
        if (aggressor->side == Side::Bid) {
            match_bid(aggressor);
        } else {
            match_ask(aggressor);
        }
    }

    void match_bid(Order* aggressor) {
        while (aggressor->remaining_qty.value > 0) {
            PriceLevel* level = book_.best_ask_level();
            if (!level || level->price > aggressor->price) break;

            Price fill_price = level->price;
            match_at_level(aggressor, level);

            if (level->is_empty()) book_.erase_ask_level(fill_price);
        }
    }

    void match_ask(Order* aggressor) {
        while (aggressor->remaining_qty.value > 0) {
            PriceLevel* level = book_.best_bid_level();
            if (!level || level->price < aggressor->price) break;

            Price fill_price = level->price;
            match_at_level(aggressor, level);

            if (level->is_empty()) book_.erase_bid_level(fill_price);
        }
    }

    void match_at_level(Order* aggressor, PriceLevel* level) {
        while (aggressor->remaining_qty.value > 0 && !level->is_empty()) {
            Order* resting = level->head;
            uint32_t fill_qty = std::min(aggressor->remaining_qty.value, resting->remaining_qty.value);

            aggressor->remaining_qty.value -= fill_qty;
            resting->remaining_qty.value -= fill_qty;
            level->total_qty -= Quantity{fill_qty};

            trades_.push_back(
                Trade{resting->id, aggressor->id, level->price, Quantity{fill_qty}, aggressor->side});

            if (resting->remaining_qty.value == 0) {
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
