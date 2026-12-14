#pragma once
#include <cstddef>

namespace swamp::vmem {
    std::size_t page_size();

    void* reserve(std::size_t size);
    bool commit(void* ptr, std::size_t size);
    void decommit(void* ptr, std::size_t size);
    void release(void* ptr, std::size_t size);
}