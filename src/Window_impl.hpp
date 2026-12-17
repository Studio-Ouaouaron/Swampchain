#pragma once
#include <SDL3/SDL.h>
#include "swampchain/device.h"
#include <array>

namespace swamp {
    struct FrameSlot
    {
        VkSemaphore acquired = VK_NULL_HANDLE;
        Ticket ticket;
    };

    struct WindowData
    {
        using Error = Window::Error;
        static constexpr std::string_view kName = "Window";

        std::expected<void, Error> init(DeviceImpl& device, const Window::CreateInfo& info);
        void deinit(DeviceImpl& device);


        bool create_swapchain(DeviceImpl& device);
        void destroy_swapchain(DeviceImpl& device);

        /// Returns nothing if the image is minimized
        std::optional<uint32_t> acquire(DeviceImpl& device);

        SDL_Window*  window  = nullptr;
        VkSurfaceKHR surface = VK_NULL_HANDLE;

        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        VkExtent2D extent = {};
        int sdl_width = 0, sdl_height = 0;


        std::vector<VkImage> images;
        std::vector<VkSemaphore> render_finished;


        std::array<FrameSlot, 2> slots;
        std::size_t              current = 0;
        bool                     dirty   = false;
    };

    void store_handle(SDL_Window* window, Handle<WindowData> handle);
    Handle<WindowData> load_handle(SDL_Window* window);
}
