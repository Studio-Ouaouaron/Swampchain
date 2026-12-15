#pragma once
#include <volk.h>
#include <functional>
#include "swampchain/device.h"
#include "GenerationnalPool.h"
#include "Window_impl.hpp"


namespace swamp {
    /// Internal state as to not expose vulkan directly to the library user.
    struct DeviceImpl
    {
        inline static bool exists = false; /// Only one device may exist at a time.

        bool sdl_initialized{false};
        VkInstance instance                      = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT debug_messenger = VK_NULL_HANDLE;
        std::function<void(Severity, std::string_view)> message_handler;

        VkPhysicalDevice physical_device         = VK_NULL_HANDLE;
        VkDevice device                          = VK_NULL_HANDLE;

        struct QueueEntry {
            uint32_t queue_family_index{0};
            VkQueue queue{VK_NULL_HANDLE};
        };

        QueueEntry main_queue;

        /// Created objects.
        std::tuple<
            GenerationalPool<WindowData>
        > pools;

        explicit DeviceImpl(const Device::CreateInfo& create_info)
            : pools{create_info.window_cap}
        {
            exists = true;
        }

        template <class Data>
        GenerationalPool<Data>& pool() { return std::get<GenerationalPool<Data>>(pools); }

        ~DeviceImpl()
        {
            exists = false;

            if (device != VK_NULL_HANDLE)           vkDestroyDevice(device, nullptr);
            if (debug_messenger != VK_NULL_HANDLE)  vkDestroyDebugUtilsMessengerEXT(instance, debug_messenger, nullptr);
            if (instance != VK_NULL_HANDLE)         vkDestroyInstance(instance, nullptr);
            if (sdl_initialized) SDL_Quit();
        };

        template <class Data, class Info>
        std::expected<Handle<Data>, typename Data::Error>
        create_resource(const Info& info)
        {
            using Error = typename Data::Error;
            auto& resources = pool<Data>();

            auto handle = resources.create();
            if (!handle)
                return std::unexpected(Error{Error::Code::OUT_OF_POOL_MEMORY});

            Data& data = *resources.get(*handle);
            if (auto result = data.init(*this, info); !result) {
                data.deinit(*this);
                resources.destroy(*handle);
                return std::unexpected(result.error());
            }
            return *handle;
        }

        template <class Data>
        void destroy_resource(Handle<Data> handle)
        {
            auto& resources = pool<Data>();

            Data* data = resources.get(handle);
            if (!data) return;
            data->deinit(*this);
            resources.destroy(handle);
        }
    };



}