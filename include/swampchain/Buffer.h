#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

#include "Error.hpp"
#include "Resource.h"

namespace swamp {
    struct BufferData;
    struct ReadbackData;

    template <class T>
    concept GpuType = std::is_trivially_copyable_v<T> && std::is_standard_layout_v<T>
                   && !std::is_pointer_v<T> && !std::is_same_v<T, bool> && !std::is_const_v<T>;

    enum class BufferErrorCode { UNKNOWN, OUT_OF_POOL_MEMORY, INVALID_SIZE, BUFFER_CREATION_FAILED };
    using BufferError = Error<BufferErrorCode>;


    class SliceBase : public Resource<BufferData>
    {
    public:
        [[nodiscard]] uint64_t address() const;

    protected:
        friend class Device;
        friend class Commands;
        SliceBase(DeviceImpl* device, Handle<BufferData> handle, uint64_t offset, uint64_t size)
            : Resource(device, handle), offset_(offset), size_(size) {}

        [[nodiscard]] SliceBase part(uint64_t first, uint64_t count, uint64_t element_size) const;

        uint64_t offset_;
        uint64_t size_;
    };


    template <GpuType T>
    class Slice : public SliceBase
    {
    public:
        [[nodiscard]] uint64_t size() const { return size_ / sizeof(T); }
        [[nodiscard]] Slice slice(uint64_t first, uint64_t count) const { return Slice{part(first, count, sizeof(T))}; }

    protected:
        friend class Device;
        friend class Commands;
        explicit Slice(const SliceBase& base) : SliceBase(base) {}
    };

    template <GpuType T>
    class Buffer : public Slice<T>
    {
        friend class Device;
        explicit Buffer(const SliceBase& base) : Slice<T>(base) {}
    };

    template <GpuType T>
    class Temp : public Slice<T>
    {
    public:
        /// Should only write, read operations are very slow
        T& operator[](uint64_t i) const
        {
            if (i >= values_.size()) (void)this->part(i, 1, sizeof(T)); // stops with a message
            return values_[i];
        }
        [[nodiscard]] std::span<T> values() const { return values_; }

    private:
        friend class Commands;
        Temp(const SliceBase& base, T* first) : Slice<T>(base), values_(first, this->size()) {}
        std::span<T> values_;
    };

    bool readback_ready(const ReadbackData& data);
    std::span<const std::byte> readback_wait(const ReadbackData& data);

    template <GpuType T>
    class Readback
    {
    public:
        [[nodiscard]] bool is_ready() const { return readback_ready(*data_); }

        [[nodiscard]] std::optional<std::vector<T>> try_get() const
        {
            if (!is_ready()) return std::nullopt;
            return get();
        }

        [[nodiscard]] std::vector<T> get() const
        {
            const std::span<const std::byte> bytes = readback_wait(*data_);
            std::vector<T> values(bytes.size() / sizeof(T));
            std::memcpy(values.data(), bytes.data(), bytes.size());
            return values;
        }

    private:
        friend class Commands;
        explicit Readback(std::shared_ptr<ReadbackData> data) : data_(std::move(data)) {}
        std::shared_ptr<ReadbackData> data_;
    };
}