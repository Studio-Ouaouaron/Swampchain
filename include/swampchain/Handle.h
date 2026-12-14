#pragma once
#include <cstdint>

template <typename T>
struct Handle
{
    uint32_t index = 0;
    uint32_t generation = 0;   // 0 = null handle

    explicit operator bool() const noexcept { return generation != 0; }
    bool operator==(const Handle&) const = default;
};
