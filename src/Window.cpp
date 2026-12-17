#include "swampchain/Window.h"

#include <cassert>
#include "resource_impl.hpp"
#include "Window_impl.hpp"
#include "SDL3/SDL_vulkan.h"
#include "device_impl.hpp"

#include "swampchain/Resource.h"


namespace swamp
{
    template class Resource<WindowData>;

    std::expected<void, WindowData::Error>
    WindowData::init(DeviceImpl& device, const Window::CreateInfo& info)
    {
        window = SDL_CreateWindow(info.title.c_str(), info.width, info.height,
                                  SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
        if (!window)
            return std::unexpected(Error{Error::Code::WINDOW_CREATION_FAILED});

        if (!SDL_Vulkan_CreateSurface(window, device.instance, nullptr, &surface))
            return std::unexpected(Error{Error::Code::SURFACE_CREATION_FAILED});

        const VkSemaphoreCreateInfo semaphore_info = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        for (FrameSlot& slot : slots)
        {
            device.check(vkCreateSemaphore(device.device, &semaphore_info, nullptr, &slot.acquired), "vkCreateSemaphore");
        }

        create_swapchain(device);
        return {};
    }

    void
    WindowData::deinit(DeviceImpl& device)
    {
        destroy_swapchain(device);

        for (FrameSlot& slot : slots)
        {
            vkDestroySemaphore(device.device, slot.acquired, nullptr);
            slot = {};
        }

        if (surface) SDL_Vulkan_DestroySurface(device.instance, surface, nullptr);
        if (window)  SDL_DestroyWindow(window);
        surface = VK_NULL_HANDLE;
        window  = nullptr;
    }


    bool
    WindowData::create_swapchain(DeviceImpl& device)
    {
        SDL_GetWindowSizeInPixels(window, &sdl_width, &sdl_height);

        VkSurfaceCapabilitiesKHR caps;
        device.check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device.physical_device, surface, &caps),
                     "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        extent = caps.currentExtent;
        if (extent.width == UINT32_MAX)
        {
            int width = 0, height = 0;
            SDL_GetWindowSizeInPixels(window, &width, &height);
            extent.width  = std::clamp(static_cast<uint32_t>(width),  caps.minImageExtent.width,  caps.maxImageExtent.width);
            extent.height = std::clamp(static_cast<uint32_t>(height), caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        if (extent.width == 0 || extent.height == 0) return false;

        uint32_t format_count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(device.physical_device, surface, &format_count, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(format_count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device.physical_device, surface, &format_count, formats.data());

        VkSurfaceFormatKHR format = formats.at(0);
        for (const VkSurfaceFormatKHR& f : formats) {
            if (f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) { format = f; break; }
        }
        uint32_t image_count = caps.minImageCount + 1;
        if (caps.maxImageCount > 0) image_count = std::min(image_count, caps.maxImageCount);

        const VkSwapchainCreateInfoKHR info = {
            .sType            = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .surface          = surface,
            .minImageCount    = image_count,
            .imageFormat      = format.format,
            .imageColorSpace  = format.colorSpace,
            .imageExtent      = extent,
            .imageArrayLayers = 1,
            .imageUsage       = VK_IMAGE_USAGE_TRANSFER_DST_BIT, // we only clear or blit to it
            .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .preTransform     = caps.currentTransform,
            .compositeAlpha   = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            .presentMode      = VK_PRESENT_MODE_FIFO_KHR, // VSync, always supported
            .clipped          = VK_TRUE,
        };
        device.check(vkCreateSwapchainKHR(device.device, &info, nullptr, &swapchain), "vkCreateSwapchainKHR");

        vkGetSwapchainImagesKHR(device.device, swapchain, &image_count, nullptr);
        images.resize(image_count);
        vkGetSwapchainImagesKHR(device.device, swapchain, &image_count, images.data());

        const VkSemaphoreCreateInfo semaphore_info = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        render_finished.resize(image_count);
        for (VkSemaphore& semaphore : render_finished)
        {
            device.check(vkCreateSemaphore(device.device, &semaphore_info, nullptr, &semaphore), "vkCreateSemaphore");
        }
        return true;
    }

    void
    WindowData::destroy_swapchain(DeviceImpl& device)
    {
        if (!swapchain) return;
        vkDeviceWaitIdle(device.device);

        for (VkSemaphore semaphore : render_finished)
        {
            vkDestroySemaphore(device.device, semaphore, nullptr);
        }
        vkDestroySwapchainKHR(device.device, swapchain, nullptr);

        render_finished.clear();
        images.clear();
        swapchain = VK_NULL_HANDLE;
    }

    std::optional<uint32_t>
    WindowData::acquire(DeviceImpl& device)
    {
        FrameSlot& slot = slots[current];
        slot.ticket.wait();

        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        if (width != sdl_width || height != sdl_height) dirty = true;

        for (int attempt = 0; attempt < 2; ++attempt)
        {
            if (dirty || !swapchain)
            {
                destroy_swapchain(device);
                if (!create_swapchain(device)) return std::nullopt; // minimized
                dirty = false;
            }

            uint32_t index = 0;
            const VkResult result = vkAcquireNextImageKHR(device.device, swapchain, UINT64_MAX,
                                                          slot.acquired, VK_NULL_HANDLE, &index);
            if (result == VK_ERROR_OUT_OF_DATE_KHR) { dirty = true; continue; }      // recreate and retry
            if (result == VK_SUBOPTIMAL_KHR)        { dirty = true; return index; }  // usable, recreate next time
            device.check(result, "vkAcquireNextImageKHR");
            return index;
        }
        return std::nullopt;
    }


    static constexpr const char* kHandleProperty = "swampchain.handle";

    void
    store_handle(SDL_Window* window, Handle<WindowData> handle)
    {
        const uint64_t packed = uint64_t{handle.generation} << 32 | handle.index;
        SDL_SetNumberProperty(SDL_GetWindowProperties(window), kHandleProperty, static_cast<Sint64>(packed));
    }

    Handle<WindowData>
    load_handle(SDL_Window* window)
    {
        if (!window) return {};
        const auto packed = static_cast<uint64_t>(SDL_GetNumberProperty(SDL_GetWindowProperties(window), kHandleProperty, 0));
        return {.index = static_cast<uint32_t>(packed), .generation = static_cast<uint32_t>(packed >> 32)};
    }

    void
    Window::capture_mouse(bool captured)
    {
        SDL_SetWindowRelativeMouseMode(data().window, captured);
    }
}
