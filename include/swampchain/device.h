#pragma once
#include <memory>
#include <expected>
#include <functional>

#include "Commands.h"
#include "ComputePipeline.h"
#include "Error.hpp"
#include "Image.h"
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
        };

        static std::expected<Device, Error> create(const CreateInfo&);

        Ticket submit(const std::function<void(Commands&)>& record);

        void reload_shaders();

        [[nodiscard]] std::expected<Window, Window::Error> create_window(const Window::CreateInfo &);
        void destroy_window(Window);

        [[nodiscard]] std::expected<Image, Image::Error> create_image(const Image::CreateInfo &);
        void destroy_image(Image);

        [[nodiscard]] std::expected<ComputePipeline, PipelineError> create_compute_pipeline(const ComputePipeline::CreateInfo&);
        void destroy_pipeline(ComputePipeline);

        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;
        ~Device();
    private:
        explicit Device(std::unique_ptr<DeviceImpl> impl);


        std::unique_ptr<DeviceImpl> impl_;
    };
}
