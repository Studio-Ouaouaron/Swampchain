#pragma once
#include <memory>
#include <expected>
#include <functional>

#include "Window.h"

namespace swamp {
    enum class Severity { Verbose, Info, Warning, Error };
    class Device
    {
    public:
        enum class ErrorCode {
            UNKNOWN,
            NULL_ERROR_HANDLER,
            VULKAN_LOADER_NOT_FOUND,
            VALIDATION_LAYER_NOT_AVAILABLE,
            INSTANCE_CREATION_FAILED,
            NO_PHYSICAL_DEVICE_FOUND,
            NO_SUITABLE_DEVICE_FOUND,
            FAILED_TO_CREATE_DEVICE,
        };
        class Error
        {
        public:
            explicit Error(ErrorCode code = ErrorCode::UNKNOWN) : code_(code) { };
            [[nodiscard]] ErrorCode code() const { return code_; }
        private:
            ErrorCode code_ = ErrorCode::UNKNOWN;
        };


        struct CreateInfo
        {
            bool enable_validation{false};
            std::function<void(Severity, std::string_view message)> message_handler = nullptr;
        };

        static std::expected<Device, Error> create(const CreateInfo&);

        Window createWindow(const Window::CreateInfo &) const;

        Device(Device&&) noexcept;
        Device& operator=(Device&&) noexcept;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;
        ~Device();
    private:
        struct Impl;
        explicit Device(std::unique_ptr<Impl> impl);


        std::unique_ptr<Impl> impl_;
    };
}
