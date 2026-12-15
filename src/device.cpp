#include "swampchain/device.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <optional>
#include <vector>
#include <volk.h>
#include "Window_impl.hpp"
#include "GenerationnalPool.h"
#include "device_impl.hpp"

namespace swamp
{

    struct QueueSupport
    {
        std::optional<uint32_t> main_queue_index = std::nullopt;

        explicit operator bool() const { return main_queue_index.has_value(); }
    };
    QueueSupport get_queue_support(VkPhysicalDevice device)
    {
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

        auto find_queue_family_index = [&queueFamilies](VkQueueFlags include, VkQueueFlags exclude) -> std::optional<uint32_t> {
            for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilies.size()); ++i)
            {
                const VkQueueFlags flags = queueFamilies[i].queueFlags;
                if ((flags & include) == include && (flags & exclude) == 0) {
                    return i;
                }
            }
            return std::nullopt;
        };

        return QueueSupport
        {
            .main_queue_index = find_queue_family_index(VK_QUEUE_GRAPHICS_BIT, 0),
        };
    }


    static VkBool32
    debug_callback(
        VkDebugUtilsMessageSeverityFlagBitsEXT      messageSeverity,
        VkDebugUtilsMessageTypeFlagsEXT             messageTypes,
        const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
        void*                                       pUserData
    ) {
        const auto& handler = *static_cast<std::function<void(Severity, std::string_view)>*>(pUserData);

        Severity s = Severity::Verbose;
        if      (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)   s = Severity::Error;
        else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) s = Severity::Warning;
        else if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT)    s = Severity::Info;

        if (handler) handler(s, pCallbackData->pMessage);
        return VK_FALSE;
    }


    std::expected<Device, Device::Error>
    Device::create(const CreateInfo& create_info)
    {
        if (DeviceImpl::exists) {
            return std::unexpected<Error>(ErrorCode::DEVICE_ALREADY_EXISTS);
        }
        auto impl = std::make_unique<DeviceImpl>(create_info);

        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
        {
            return std::unexpected<Device::Error>(Device::ErrorCode::VIDEO_INITIALIZATION_FAILED);
        }
        impl->sdl_initialized = true;

        if (create_info.enable_validation && create_info.message_handler == nullptr)
        {
            return std::unexpected(Error{ErrorCode::NULL_ERROR_HANDLER});
        }

        // Loads the Vulkan loader (libvulkan) at runtime; fails if it isn't installed.
        if (volkInitialize() != VK_SUCCESS)
        {
            return std::unexpected(Error{ErrorCode::VULKAN_LOADER_NOT_FOUND});
        }


#pragma region Instance Creation
        std::vector<const char*> instance_layers;
        std::vector<const char*> instance_extensions;
        if (create_info.enable_validation)
        {
            constexpr const char* validation_layer = "VK_LAYER_KHRONOS_validation";
            instance_layers.push_back(validation_layer);
            instance_extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }

        uint32_t sdl_extension_count = 0;
        auto sdl_extensions = SDL_Vulkan_GetInstanceExtensions(&sdl_extension_count);
        for (int i = 0; i < sdl_extension_count; ++i) {
            instance_extensions.push_back(sdl_extensions[i]);
        }

        VkApplicationInfo appInfo = {
            .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
            .pNext = nullptr,
            .apiVersion = VK_API_VERSION_1_4,
        };
        const VkInstanceCreateInfo createInfo = {
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .pApplicationInfo = &appInfo,
            .enabledLayerCount = static_cast<uint32_t>(instance_layers.size()),
            .ppEnabledLayerNames = instance_layers.data(),
            .enabledExtensionCount = static_cast<uint32_t>(instance_extensions.size()),
            .ppEnabledExtensionNames = instance_extensions.data(),
        };

        if (vkCreateInstance(&createInfo, nullptr, &impl.get()->instance) != VK_SUCCESS) {
            return std::unexpected(Error{ErrorCode::INSTANCE_CREATION_FAILED});
        }
        volkLoadInstance(impl.get()->instance);


        if (create_info.enable_validation)
        {
            impl.get()->message_handler = create_info.message_handler;

            VkDebugUtilsMessengerCreateInfoEXT debug_create_info = {
                .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
                .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
                .messageType =     VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
                .pfnUserCallback = debug_callback,
                .pUserData = &impl.get()->message_handler
            };
            vkCreateDebugUtilsMessengerEXT(impl.get()->instance, &debug_create_info, nullptr,
                                           &impl.get()->debug_messenger);
        }
#pragma endregion



#pragma region Physical Device Selection
        uint32_t physical_device_count = 0;
        vkEnumeratePhysicalDevices(impl.get()->instance, &physical_device_count, nullptr);
        if (physical_device_count == 0)
        {
            return std::unexpected(Error{ErrorCode::NO_PHYSICAL_DEVICE_FOUND});
        }
        std::vector<VkPhysicalDevice> physical_device_list{physical_device_count};
        vkEnumeratePhysicalDevices(impl.get()->instance, &physical_device_count, physical_device_list.data());

        auto score_device = [](VkPhysicalDevice device) -> int
        {
            int score = 0;
            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(device, &props);
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
            {
                score += 1000;
            }

            if (!get_queue_support(device))
            {
                return -1;
            }

            return score;
        };

        int highest_device_score{-1};

        for (VkPhysicalDevice device : physical_device_list)
        {
            int score = score_device(device);
            if (score > highest_device_score) {
                highest_device_score = score;
                impl.get()->physical_device = device;
            }
        }
        if (highest_device_score == -1) {
            return std::unexpected(Error{ErrorCode::NO_SUITABLE_DEVICE_FOUND});
        }
#pragma endregion

#pragma region Logical Device Creation
        std::vector<const char*> extension_names =
        {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME
        };


        QueueSupport queue_support = get_queue_support(impl.get()->physical_device);
        std::vector<VkDeviceQueueCreateInfo> queue_create_infos;
        float queue_priority = 1.0f;
        queue_create_infos.push_back(VkDeviceQueueCreateInfo{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .pNext = nullptr,
            .flags = 0,
            .queueFamilyIndex = queue_support.main_queue_index.value(),
            .queueCount = static_cast<uint32_t>(1),
            .pQueuePriorities = &queue_priority,
        });

        VkPhysicalDeviceVulkan12Features features12 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .descriptorIndexing                           = VK_TRUE,
            .shaderStorageImageArrayNonUniformIndexing    = VK_TRUE,
            .descriptorBindingStorageImageUpdateAfterBind = VK_TRUE,
            .descriptorBindingUpdateUnusedWhilePending    = VK_TRUE,
            .descriptorBindingPartiallyBound              = VK_TRUE,
            .runtimeDescriptorArray                       = VK_TRUE,
            .scalarBlockLayout                            = VK_TRUE,
            .bufferDeviceAddress                          = VK_TRUE,
        };
        VkPhysicalDeviceVulkan13Features features13 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &features12,
            .synchronization2 = VK_TRUE,
            .dynamicRendering = VK_TRUE,
        };

        VkDeviceCreateInfo device_create_info = {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pNext = &features13,
            .flags = 0,
            .queueCreateInfoCount = static_cast<uint32_t>(queue_create_infos.size()),
            .pQueueCreateInfos = queue_create_infos.data(),
            .enabledExtensionCount = static_cast<uint32_t>(extension_names.size()),
            .ppEnabledExtensionNames = extension_names.data(),
        };
        if (vkCreateDevice(impl.get()->physical_device, &device_create_info, nullptr, &impl.get()->device) != VK_SUCCESS)
        {
            return std::unexpected(Error{ErrorCode::FAILED_TO_CREATE_DEVICE});
        }

        volkLoadDevice(impl.get()->device);
#pragma endregion

        impl.get()->main_queue.queue_family_index = queue_support.main_queue_index.value();
        vkGetDeviceQueue(impl->device, impl->main_queue.queue_family_index, 0, &impl->main_queue.queue);



        return Device(std::move(impl));
    }

#pragma region Resource creation

    /// Window;
    std::expected<Window, Window::Error> Device::create_window(const Window::CreateInfo &info) {
        auto handle = impl_->create_resource<WindowData>(info);
        if (!handle) return std::unexpected(handle.error());
        return Window{impl_.get(), *handle};
    }
    void Device::destroy_window(Window win)
    {
        impl_->destroy_resource(win.handle_);
    }


#pragma endregion


    Device::Device(std::unique_ptr<DeviceImpl> impl) : impl_(std::move(impl)) { }


    Device::~Device() = default;
    Device::Device(Device&&) noexcept = default;
    Device& Device::operator=(Device&&) noexcept = default;
}
