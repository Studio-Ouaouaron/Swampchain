#pragma once
#include <memory>
#include <expected>
#include <functional>

#include "Error.hpp"
#include "Window.h"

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
            DEVICE_ALREADY_EXISTS, /// Only one device at a time is supported at this time, support could be added without modifying the api but I do not see
                                   /// the point in doing so at this time for our usecase.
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
        };

        static std::expected<Device, Error> create(const CreateInfo&);

        [[nodiscard]] std::expected<Window, Window::Error> create_window(const Window::CreateInfo &);
        void destroy_window(Window);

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
