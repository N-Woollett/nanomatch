#pragma once

#include <matchbook/types.hpp>

namespace matchbook {

struct PriceLevel {
    Price price{};
    Quantity total_qty{};
    uint32_t order_count{0};
    Order* head{nullptr};
    Order* tail{nullptr};

    bool is_empty() const { return head == nullptr; }

    void push_back(Order* order) {
        order->prev = tail;
        order->next = nullptr;
        if (tail) {
            tail->next = order;
        } else {
            head = order;
        }
        tail = order;
        total_qty += order->remaining_qty;
        ++order_count;
    }

    Order* pop_front() {
        if (!head) return nullptr;
        Order* order = head;
        head = order->next;
        if (head) {
            head->prev = nullptr;
        } else {
            tail = nullptr;
        }
        order->prev = nullptr;
        order->next = nullptr;
        total_qty -= order->remaining_qty;
        --order_count;
        return order;
    }

    void remove(Order* order) {
        if (order->prev) {
            order->prev->next = order->next;
        } else {
            head = order->next;
        }
        if (order->next) {
            order->next->prev = order->prev;
        } else {
            tail = order->prev;
        }
        order->prev = nullptr;
        order->next = nullptr;
        total_qty -= order->remaining_qty;
        --order_count;
    }
};

}  // namespace matchbook
