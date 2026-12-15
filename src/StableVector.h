#pragma once

#include <memory>
#include <new>

#include "vmem.h"


namespace swamp {
    template <class T>
    class StableVector {
    public:
        explicit StableVector(const std::size_t max_elements)
            : reserved(round_up(max_elements * sizeof(T), vmem::page_size())),
              data(static_cast<T*>(vmem::reserve(reserved))) {
            if (!data) throw std::bad_alloc{};
        }
        ~StableVector() {
            reset();
        }

        /// Not thread safe
        template <class... Args>
        [[nodiscard]] T* emplace_back(Args&&... args)
        {
            const std::size_t needed = (size_ + 1) * sizeof(T);
            if (needed > reserved)
                return nullptr; /// out of memory

            if (needed > committed) {
                const std::size_t grow = std::min(round_up(needed - committed, kCommitChunk),
                                                  reserved - committed);
                if (!vmem::commit(reinterpret_cast<std::byte*>(data) + committed, grow))
                    return nullptr;
                committed += grow;
            }

            T* item = std::construct_at(data + size_, std::forward<Args>(args)...);
            ++size_;
            return item;
        }

        /// Not thread safe
        T* push_back(T item) { return emplace_back(std::move(item)); }

        /// Thread safe
        T&       operator[](std::size_t i)       { return data[i]; }
        /// Thread safe
        const T& operator[](std::size_t i) const { return data[i]; }
        [[nodiscard]] std::size_t size() const { return size_; }
        [[nodiscard]] std::size_t capacity() const { return reserved / sizeof(T); }

        StableVector(StableVector const&) = delete;
        StableVector& operator=(StableVector const&) = delete;
    private:
        void reset() noexcept
        {
            if (data)
            {
                std::destroy_n(data, size_);
                vmem::release(data, reserved);
            }
            data = nullptr;
            reserved = size_ = committed = 0;
        }

        static constexpr std::size_t kCommitChunk = 16 * 1024;
        static std::size_t round_up(const std::size_t n, const std::size_t a) { return (n + a - 1) / a * a; }

        std::size_t reserved;
        T *data;
        std::size_t size_ = 0;
        std::size_t committed = 0;
    };
}