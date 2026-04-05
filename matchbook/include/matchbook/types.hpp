#pragma once

#include <cassert>
#include <climits>
#include <compare>
#include <cstdint>
#include <functional>
#include <type_traits>

namespace matchbook {

// --- Strong type wrappers ---

struct Price {
    int32_t ticks{};

    constexpr Price() = default;
    constexpr explicit Price(int32_t t) : ticks{t} {}

    static Price from_double(double p, int64_t tick_size) {
        double raw = p * tick_size;
        assert(raw >= INT32_MIN && raw <= INT32_MAX && "price overflow in from_double");
        return Price{static_cast<int32_t>(raw)};
    }

    constexpr auto operator<=>(const Price&) const = default;
    constexpr bool operator==(const Price&) const = default;

    // Subtraction yields a tick difference, not a Price
    constexpr int32_t operator-(const Price& rhs) const { return ticks - rhs.ticks; }
};

struct Quantity {
    uint32_t value{};

    constexpr Quantity() = default;
    constexpr explicit Quantity(uint32_t v) : value{v} {}

    constexpr auto operator<=>(const Quantity&) const = default;
    constexpr bool operator==(const Quantity&) const = default;

    constexpr bool is_zero() const { return value == 0; }

    constexpr Quantity operator+(const Quantity& rhs) const { return Quantity{value + rhs.value}; }
    constexpr Quantity operator-(const Quantity& rhs) const {
        assert(value >= rhs.value && "quantity underflow");
        return Quantity{value - rhs.value};
    }
    constexpr Quantity& operator+=(const Quantity& rhs) {
        value += rhs.value;
        return *this;
    }
    constexpr Quantity& operator-=(const Quantity& rhs) {
        assert(value >= rhs.value && "quantity underflow");
        value -= rhs.value;
        return *this;
    }
};

constexpr Quantity min(Quantity a, Quantity b) { return a < b ? a : b; }

struct OrderId {
    uint64_t value{};

    constexpr OrderId() = default;
    constexpr explicit OrderId(uint64_t v) : value{v} {}

    constexpr bool operator==(const OrderId&) const = default;
};

// Monotonic OrderId generator
class OrderIdGenerator {
  public:
    OrderId next() { return OrderId{++counter_}; }

  private:
    uint64_t counter_{0};
};

// --- Enums ---

enum class Side : uint8_t { Bid = 0, Ask = 1 };

enum class OrderType : uint8_t { Limit = 0, Market, IOC, FOK, PostOnly };

enum class TimeInForce : uint8_t { GTC = 0, DAY, IOC, FOK };

// --- Timestamp ---

using Timestamp = uint64_t;

// --- Order struct ---
// Hot fields (price, remaining_qty, side, intrusive pointers) are contiguous and first.
// Cold fields (id, timestamp, type, tif, original quantity) follow.

struct alignas(64) Order {
    // Hot path fields
    Price price;                // 4 bytes
    Quantity remaining_qty;     // 4 bytes
    Side side;                  // 1 byte
    uint8_t pad[3]{};           // 3 bytes padding
    Order* prev{};              // 8 bytes (intrusive list)
    Order* next{};              // 8 bytes (intrusive list)

    // Cold fields
    OrderId id;                 // 8 bytes
    Timestamp timestamp{};      // 8 bytes
    Quantity quantity;           // 4 bytes (original quantity)
    OrderType type;             // 1 byte
    TimeInForce tif;            // 1 byte
    // implicit padding: 2 bytes
    // Total: 4+4+1+3+8+8+8+8+4+1+1+2 = 52 bytes (fits in 64-byte cache line)
};

static_assert(sizeof(Order) <= 64, "Order must fit in one cache line!");
static_assert(alignof(Order) == 64, "Order must be cache-line aligned!");
static_assert(std::is_trivially_copyable_v<Order>, "Order must be trivially copyable!");

}  // namespace matchbook

template <>
struct std::hash<matchbook::OrderId> {
    std::size_t operator()(const matchbook::OrderId& id) const noexcept { return std::hash<uint64_t>{}(id.value); }
};
