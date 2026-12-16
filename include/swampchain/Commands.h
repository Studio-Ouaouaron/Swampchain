#pragma once
#include <functional>
#include <string_view>

#include "Buffer.h"
#include "Color.h"
#include "ComputePass.h"
#include "GraphicsPass.h"
#include "Image.h"

namespace swamp
{
    struct DeviceImpl;
    class Device;
    struct CommandSlot;
    class Window;

    /// Records GPU work. Only valid inside the function given to Device::submit().
    class Commands
    {
    public:
        Commands(const Commands&) = delete;
        Commands& operator=(const Commands&) = delete;

        void compute(std::string_view name, const std::function<void(ComputePass&)>& record);

        void graphics(std::string_view name, const Targets& targets, const std::function<void(GraphicsPass&)>& record);

        void clear(const Image& image, const Color& color);

        void present(const Window& window, const Image& image);

        template <GpuType T>
        [[nodiscard]] Temp<T> alloc_temp(uint64_t count)
        {
            const auto [slice, cpu] = alloc_temp_bytes(count, sizeof(T), alignof(T));
            return Temp<T>{slice, reinterpret_cast<T*>(cpu)};
        }

        template <GpuType T> requires (!std::ranges::range<T>)
        [[nodiscard]] Temp<T> upload(const T& value) { return upload(std::span{&value, 1}); }

        template <std::ranges::contiguous_range R> requires GpuType<std::ranges::range_value_t<R>>
        [[nodiscard]] auto upload(const R& values)
        {
            const auto temp = alloc_temp<std::ranges::range_value_t<R>>(std::ranges::size(values));
            std::ranges::copy(values, temp.values().begin());
            return temp;
        }

        template <GpuType T>
        void copy(const Slice<T>& from, const std::type_identity_t<Slice<T>>& to) { copy_bytes(from, to); }

        template <GpuType T>
        void write(const Slice<T>& to, std::span<const std::type_identity_t<T>> values)
        {
            if (values.empty()) return;
            copy(Slice<T>{upload(values)}, to.slice(0, values.size()));
        }
        template <GpuType T>
        [[nodiscard]] Readback<T> read(const Slice<T>& from) { return Readback<T>{read_bytes(from)}; }

    private:
        friend struct DeviceImpl;
        friend class Device;
        friend class ComputePass;
        friend class GraphicsPass;
        Commands(DeviceImpl& device, CommandSlot& slot) : device_(device), slot_(slot) {}

        struct TempBytes { SliceBase slice; std::byte* cpu; };
        TempBytes alloc_temp_bytes(uint64_t count, uint64_t element_size, uint64_t align);
        void copy_bytes(const SliceBase& from, const SliceBase& to);
        std::shared_ptr<ReadbackData> read_bytes(const SliceBase& from);

        void draw_indirect(const SliceBase& draws, uint32_t count);
        static Format format_of(const Image& image);

        void barrier();
        void prepare(ImageData& data);

        DeviceImpl&  device_;
        CommandSlot& slot_;
        bool in_graphics_ = false;
    };
}
