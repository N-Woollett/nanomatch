#pragma once

#include <matchbook/price_level.hpp>
#include <matchbook/types.hpp>

#include <cassert>
#include <map>
#include <optional>
#include <unordered_map>

namespace matchbook {

class OrderBook {
  public:
    void add_order(Order* order) {
        if (order->side == Side::Bid) {
            add_to_levels(bids_, order);
        } else {
            add_to_levels(asks_, order);
        }
        orders_[order->id] = order;
    }

    Order* cancel_order(OrderId id) {
        auto it = orders_.find(id);
        if (it == orders_.end()) return nullptr;

        Order* order = it->second;
        orders_.erase(it);

        if (order->side == Side::Bid) {
            remove_from_levels(bids_, order);
        } else {
            remove_from_levels(asks_, order);
        }
        return order;
    }

    std::optional<Price> get_best_bid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }

    std::optional<Price> get_best_ask() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }

    PriceLevel* best_bid_level() {
        if (bids_.empty()) return nullptr;
        return &bids_.begin()->second;
    }

    PriceLevel* best_ask_level() {
        if (asks_.empty()) return nullptr;
        return &asks_.begin()->second;
    }

    void erase_bid_level(Price price) { bids_.erase(price); }
    void erase_ask_level(Price price) { asks_.erase(price); }

    std::size_t order_count() const { return orders_.size(); }
    std::size_t bid_level_count() const { return bids_.size(); }
    std::size_t ask_level_count() const { return asks_.size(); }

    bool is_empty() const { return orders_.empty(); }

    void remove_order_from_map(OrderId id) { orders_.erase(id); }

    const auto& orders() const { return orders_; }

    bool verify_integrity() const {
        if (!bids_.empty() && !asks_.empty()) {
            if (bids_.begin()->first >= asks_.begin()->first) return false;
        }

        std::size_t total = 0;
        for (const auto& [price, level] : bids_) total += level.order_count;
        for (const auto& [price, level] : asks_) total += level.order_count;
        if (total != orders_.size()) return false;

        for (const auto& [id, order] : orders_) {
            if (!order_reachable(order)) return false;
        }
        return true;
    }

  private:
    template <typename Map>
    static void add_to_levels(Map& levels, Order* order) {
        auto [it, inserted] = levels.try_emplace(order->price, PriceLevel{});
        if (inserted) it->second.price = order->price;
        it->second.push_back(order);
    }

    template <typename Map>
    static void remove_from_levels(Map& levels, Order* order) {
        auto it = levels.find(order->price);
        assert(it != levels.end() && "order price level missing from book");
        it->second.remove(order);
        if (it->second.is_empty()) levels.erase(it);
    }

    bool order_reachable(const Order* order) const {
        const PriceLevel* level = nullptr;
        if (order->side == Side::Bid) {
            auto it = bids_.find(order->price);
            if (it == bids_.end()) return false;
            level = &it->second;
        } else {
            auto it = asks_.find(order->price);
            if (it == asks_.end()) return false;
            level = &it->second;
        }
        for (Order* curr = level->head; curr; curr = curr->next) {
            if (curr == order) return true;
        }
        return false;
    }

    std::map<Price, PriceLevel, std::greater<Price>> bids_;
    std::map<Price, PriceLevel> asks_;
    std::unordered_map<OrderId, Order*> orders_;
};

}  // namespace matchbook
