#pragma once
#include "StableVector.h"
#include "swampchain/Handle.h"


namespace swamp
{
template<class T>
class GenerationalPool
{
public:
    explicit GenerationalPool(uint32_t capacity) : capacity(capacity), slots{capacity} {}
    enum class ErrorCode
    {
        UNKNOWN,
        OUT_OF_MEMORY
    };
    using Error = swamp::Error<ErrorCode>;

    ~GenerationalPool()
    {
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (slots[i].alive())
                std::destroy_at(&slots[i].value);
    }

    template <class... Args>
    std::expected<Handle<T>, Error> create(Args&&... args)
    {
        if (occupied == capacity)
        {
            return std::unexpected<Error>(ErrorCode::OUT_OF_MEMORY);
        }
        if (first_free == kNone)
        {
            const auto index = static_cast<uint32_t>(slots.size());
            if (slots.emplace_back() == nullptr) return std::unexpected<Error>(ErrorCode::OUT_OF_MEMORY);
            first_free = index;
        }

        const uint32_t index = first_free;
        Slot& s = slots[index];
        const uint32_t next = s.next_free;

        std::construct_at(&s.value, std::forward<Args>(args)...);
        first_free = next;
        ++s.generation;

        occupied++;
        return Handle<T>{index, s.generation};
    }

    void destroy(Handle<T> h)
    {
        if (!valid(h)) return;
        retire(h);
        release(h.index);
    }

    void retire(Handle<T> h)
    {
        if (valid(h)) ++slots[h.index].generation;
    }

    T& retired(uint32_t index) { return slots[index].value; }

    void release(uint32_t index)
    {
        Slot& s = slots[index];
        std::destroy_at(&s.value);
        s.next_free = first_free;
        first_free = index;
        occupied--;
    }

    template <class Fn>
    void for_each_alive(Fn&& fn)
    {
        for (std::size_t i = 0; i < slots.size(); ++i)
            if (slots[i].alive()) fn(slots[i].value);
    }

    [[nodiscard]] bool valid(Handle<T> h) const noexcept
    {
        return (h.generation & 1u)
            && h.index < slots.size()
            && slots[h.index].generation == h.generation;
    }

    T*       get(Handle<T> h)       noexcept { return valid(h) ? &slots[h.index].value : nullptr; }
    const T* get(Handle<T> h) const noexcept { return valid(h) ? &slots[h.index].value : nullptr; }

private:
    static constexpr uint32_t kNone = UINT32_MAX;

    struct Slot
    {
        union {
            uint32_t next_free;
            T value;
        };
        uint32_t generation = 0;   // odd = alive, even = free

        Slot() : next_free(kNone) {}
        ~Slot() {}
        Slot(const Slot&) = delete;
        Slot& operator=(const Slot&) = delete;

        [[nodiscard]] bool alive() const noexcept { return generation & 1u; }
    };

    uint32_t capacity;
    uint32_t occupied{0};

    StableVector<Slot> slots;
    uint32_t first_free = kNone;
};



}
