#pragma once
#include <array>
#include <memory>
#include <memory_resource>
#include <optional>
#include <utility>
namespace nexus {
/// Call release only after destroying all objects allocated from the arena.
using Arena = std::pmr::monotonic_buffer_resource;
using Pool = std::pmr::unsynchronized_pool_resource;
/// Stable slots, O(1) allocation, O(N) checked release. Pointers are valid until erase or
/// destruction. Pass only live pointers issued by this instance to erase.
template <class T, std::size_t N> class FreeList {
    struct Slot {
        std::optional<T> value;
        std::size_t next;
    };
    std::array<Slot, N> slots{};
    std::size_t head{};

  public:
    FreeList() {
        for (std::size_t i = 0; i < N; ++i)
            slots[i].next = i + 1;
    }
    FreeList(const FreeList&) = delete;
    FreeList& operator=(const FreeList&) = delete;
    template <class... Args> T* emplace(Args&&... args) {
        if (head == N)
            return nullptr;
        auto& slot = slots[head];
        auto& value = slot.value.emplace(std::forward<Args>(args)...);
        head = slot.next;
        return std::addressof(value);
    }
    bool erase(T* p) {
        if (!p)
            return false;
        for (std::size_t i = 0; i < N; ++i) {
            auto& slot = slots[i];
            if (slot.value && std::addressof(*slot.value) == p) {
                slot.value.reset();
                slot.next = head;
                head = i;
                return true;
            }
        }
        return false;
    }
};
} // namespace nexus
