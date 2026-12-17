#pragma once
#include <memory>
#include <expected>
#include <functional>

#include "Commands.h"
#include "ComputePipeline.h"
#include "Error.hpp"
#include "GraphicsPipeline.h"
#include "Image.h"
#include "input.hpp"
#include "Window.h"
#include "Ticket.h"

namespace swamp {
    enum class Severity { Verbose, Info, Warning, Error };
    struct DeviceImpl;

    class Device
    {
    public:
        enum class ErrorCode
        {
            UNKNOWN,
            VIDEO_INITIALIZATION_FAILED,
            DEVICE_ALREADY_EXISTS, /// Only one device at a time is supported at this time, support could be added without modifying the api, but I do not see
                                   /// the point in doing so at this time for our use case.
            NULL_ERROR_HANDLER,
            VULKAN_LOADER_NOT_FOUND,
            VALIDATION_LAYER_NOT_AVAILABLE,
            INSTANCE_CREATION_FAILED,
            NO_PHYSICAL_DEVICE_FOUND,
            NO_SUITABLE_DEVICE_FOUND,
            FAILED_TO_CREATE_DEVICE,
        };
        using Error = swamp::Error<ErrorCode>;

        struct CreateInfo
        {
            bool enable_validation{false};
            std::function<void(Severity, std::string_view message)> message_handler = nullptr;


            /// Hard cap set on resources, will fail to allocate more than the specified objects at a time(will return error via std::unexpected and will not throw).
            uint32_t window_cap{16};
            uint32_t image_cap{16};
            uint32_t pipeline_cap{256};
            uint32_t buffer_cap{1024};
            uint64_t temp_block_size{4 * 1024 * 1024};
        };

        static std::expected<Device, Error> create(const CreateInfo&);

        Ticket submit(const std::function<void(Commands&)>& record);

        void reload_shaders();
        [[nodiscard]] std::optional<Event> poll_event();

        template <GpuType T>
        [[nodiscard]]
        std::expected<Buffer<T>, BufferError> create_buffer(uint64_t count)
        {
            return create_buffer_bytes(count, sizeof(T)).transform([](const SliceBase& whole) { return Buffer<T>{whole}; });
        }
        template <GpuType T>
        void destroy_buffer(const Buffer<T>& buffer) { destroy_buffer_bytes(buffer); }

        template <GpuType T>
        Ticket
        write(const Slice<T>& to, std::span<const std::type_identity_t<T>> values)
        {
            return submit([&](Commands& cmd) { cmd.write(to, values); });
        }
        template <GpuType T>
        [[nodiscard]]
        std::vector<T> read(const Slice<T>& from)
        {
            std::optional<Readback<T>> result;
            submit([&](Commands& cmd) { result = cmd.read(from); });
            return result->get();
        }


        [[nodiscard]] std::expected<Window, Window::Error> create_window(const Window::CreateInfo &);
        void destroy_window(Window);

        [[nodiscard]] std::expected<Image, Image::Error> create_image(const Image::CreateInfo &);
        void destroy_image(Image);

        [[nodiscard]] std::expected<ComputePipeline, PipelineError> create_compute_pipeline(const ComputePipeline::CreateInfo&);
        void destroy_pipeline(ComputePipeline);

        [[nodiscard]] std::expected<GraphicsPipeline, PipelineError> create_graphics_pipeline(const GraphicsPipeline::CreateInfo&);
        void destroy_pipeline(GraphicsPipeline);

        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;
        ~Device();
    private:
        explicit Device(std::unique_ptr<DeviceImpl> impl);
        std::expected<SliceBase, BufferError> create_buffer_bytes(uint64_t count, uint64_t element_size);
        void destroy_buffer_bytes(const SliceBase& buffer);

        std::unique_ptr<DeviceImpl> impl_;
    };
}
