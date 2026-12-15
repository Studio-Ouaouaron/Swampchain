#pragma once
#include <SDL3/SDL.h>
#include "volk.h"
#include "swampchain/device.h"

namespace swamp {
    struct WindowData
    {
        using Error = Window::Error;

        SDL_Window*  window  = nullptr;
        VkSurfaceKHR surface = VK_NULL_HANDLE;

        std::expected<void, Error> init(DeviceImpl& device, const Window::CreateInfo& info);
        void deinit(DeviceImpl& device);
    };
}
