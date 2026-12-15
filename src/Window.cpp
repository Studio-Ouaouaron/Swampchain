#include "swampchain/Window.h"

#include <cassert>
#include "swampchain/Resource.h"
#include "resource_impl.hpp"
#include "Window_impl.hpp"
#include "SDL3/SDL_vulkan.h"
#include "device_impl.hpp"

namespace swamp
{
    template class Resource<WindowData>;

    std::expected<void, WindowData::Error> WindowData::init(DeviceImpl& device, const Window::CreateInfo& info)
    {
        window = SDL_CreateWindow(info.title.c_str(), 300, 300,
                                  SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
        if (!window)
            return std::unexpected(Error{Error::Code::WINDOW_CREATION_FAILED});

        if (!SDL_Vulkan_CreateSurface(window, device.instance, nullptr, &surface))
            return std::unexpected(Error{Error::Code::SURFACE_CREATION_FAILED});

        return {};
    }

    void WindowData::deinit(DeviceImpl& device)
    {
        if (surface) SDL_Vulkan_DestroySurface(device.instance, surface, nullptr);
        if (window)  SDL_DestroyWindow(window);
        surface = VK_NULL_HANDLE;
        window  = nullptr;
    }
}
