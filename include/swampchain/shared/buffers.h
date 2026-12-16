#pragma once
#include "../Buffer.h"

namespace swamp {
    template <class T>
    struct Ptr
    {
        uint64_t address = 0;
        Ptr() = default;
        explicit Ptr(uint64_t gpu_address) : address(gpu_address) {}

        template <class U> requires std::is_same_v<U, T>
        Ptr(const Slice<U>& slice) : address(slice.address()) {}
    };
}