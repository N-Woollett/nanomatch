#pragma once

#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <utility>

namespace matchbook {

template <typename T, std::size_t Capacity>
class ObjectPool {
    static_assert(sizeof(T) >= sizeof(void*), "Object must be at least pointer-sized");
    static_assert(Capacity > 0, "Pool capacity must be positive");

  public:
    ObjectPool() noexcept {
        storage_ = static_cast<char*>(std::aligned_alloc(alignof(T), Capacity * sizeof(T)));
        if (!storage_) return;

        // Thread free list through unused slots
        for (std::size_t i = 0; i < Capacity - 1; ++i) {
            *reinterpret_cast<void**>(storage_ + i * sizeof(T)) = storage_ + (i + 1) * sizeof(T);
        }
        *reinterpret_cast<void**>(storage_ + (Capacity - 1) * sizeof(T)) = nullptr;
        free_head_ = storage_;
    }

    ~ObjectPool() { std::free(storage_); }

    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;

    template <typename... Args>
    T* allocate(Args&&... args) noexcept {
        if (!free_head_) return nullptr;
        void* slot = free_head_;
        free_head_ = *reinterpret_cast<void**>(slot);
        return ::new (slot) T{std::forward<Args>(args)...};
    }

    void deallocate(T* ptr) noexcept {
        assert(ptr && "deallocate called with nullptr");
        assert(reinterpret_cast<char*>(ptr) >= storage_ &&
               reinterpret_cast<char*>(ptr) < storage_ + Capacity * sizeof(T) &&
               "pointer not from this pool");
        ptr->~T();
        *reinterpret_cast<void**>(ptr) = free_head_;
        free_head_ = ptr;
    }

    static constexpr std::size_t capacity() { return Capacity; }

  private:
    char* storage_{nullptr};
    void* free_head_{nullptr};
};

}  // namespace matchbook
