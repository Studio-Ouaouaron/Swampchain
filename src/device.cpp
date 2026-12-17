#include "swampchain/device.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <optional>
#include <vector>
#include <volk.h>

#include "Buffer_impl.hpp"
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
    QueueSupport get_queue_support(VkInstance instance, VkPhysicalDevice device)
    {
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

        auto find_queue_family_index = [&queueFamilies, instance, device](VkQueueFlags include, VkQueueFlags exclude, bool needs_present) -> std::optional<uint32_t> {
            for (uint32_t i = 0; i < static_cast<uint32_t>(queueFamilies.size()); ++i)
            {
                const VkQueueFlags flags = queueFamilies[i].queueFlags;
                if ((flags & include) == include && (flags & exclude) == 0) {
                    if (!needs_present) {
                        return i;
                    }else {
                        if (SDL_Vulkan_GetPresentationSupport(instance, device, i)) {
                            return i;
                        }
                    }
                }
            }
            return std::nullopt;
        };

        return QueueSupport
        {
            .main_queue_index = find_queue_family_index(VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT, 0, true),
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

        if (!SDL_Vulkan_LoadLibrary(nullptr) || volkInitialize() != VK_SUCCESS)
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

        auto score_device = [&impl](VkPhysicalDevice device) -> int
        {
            int score = 0;
            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(device, &props);
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)
            {
                score += 1000;
            }

            if (!get_queue_support(impl->instance, device))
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


        QueueSupport queue_support = get_queue_support(impl->instance, impl->physical_device);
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

        VkPhysicalDeviceVulkan11Features features11 = {
            .sType                    = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
            .storageBuffer16BitAccess = VK_TRUE,
            .shaderDrawParameters = VK_TRUE,
        };

        VkPhysicalDeviceVulkan12Features features12 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
            .pNext = &features11,
            .storageBuffer8BitAccess = VK_TRUE,
            .shaderInt8              = VK_TRUE,
            .descriptorIndexing                           = VK_TRUE,
            .shaderStorageImageArrayNonUniformIndexing    = VK_TRUE,
            .descriptorBindingStorageImageUpdateAfterBind = VK_TRUE,
            .descriptorBindingUpdateUnusedWhilePending    = VK_TRUE,
            .descriptorBindingPartiallyBound              = VK_TRUE,
            .runtimeDescriptorArray                       = VK_TRUE,
            .scalarBlockLayout                            = VK_TRUE,
            .timelineSemaphore                            = VK_TRUE,
            .bufferDeviceAddress                          = VK_TRUE,
        };
        VkPhysicalDeviceVulkan13Features features13 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &features12,
            .synchronization2 = VK_TRUE,
            .dynamicRendering = VK_TRUE,
        };

        const VkPhysicalDeviceFeatures2 features = {
            .sType    = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext    = &features13,
            .features = {
                .multiDrawIndirect              = VK_TRUE,
                .vertexPipelineStoresAndAtomics = VK_TRUE,
                .fragmentStoresAndAtomics       = VK_TRUE,
                .shaderStorageImageReadWithoutFormat  = VK_TRUE,
                .shaderStorageImageWriteWithoutFormat = VK_TRUE,
                .shaderInt16 = VK_TRUE,
            },
        };

        VkDeviceCreateInfo device_create_info = {
            .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
            .pNext = &features,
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
        const VkSemaphoreTypeCreateInfo type =
        {
            .sType         = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
            .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE,
            .initialValue  = 0,
        };
        const VkSemaphoreCreateInfo info =
        {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            .pNext = &type,
        };
        if (vkCreateSemaphore(impl->device, &info, nullptr, &impl->timeline) != VK_SUCCESS)
        {
            return std::unexpected(Error{ErrorCode::FAILED_TO_CREATE_DEVICE});
        }

        const VmaVulkanFunctions vma_functions = {
            .vkGetInstanceProcAddr = vkGetInstanceProcAddr,
            .vkGetDeviceProcAddr   = vkGetDeviceProcAddr,
        };
        const VmaAllocatorCreateInfo vma_info = {
            .flags            = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
            .physicalDevice   = impl->physical_device,
            .device           = impl->device,
            .pVulkanFunctions = &vma_functions,
            .instance         = impl->instance,
            .vulkanApiVersion = VK_API_VERSION_1_3,
        };
        if (vmaCreateAllocator(&vma_info, &impl->allocator) != VK_SUCCESS)
        {
            return std::unexpected(Error{ErrorCode::FAILED_TO_CREATE_DEVICE});
        }


        impl.get()->main_queue.queue_family_index = queue_support.main_queue_index.value();
        vkGetDeviceQueue(impl->device, impl->main_queue.queue_family_index, 0, &impl->main_queue.queue);


        impl->bindless.init(*impl, create_info.image_cap);
        if (impl->debug) impl->shader_errors.init(*impl, create_info.pipeline_cap);

        return Device(std::move(impl));
    }

#pragma region Resource creation

    /// Window;
    std::expected<Window, Window::Error> Device::create_window(const Window::CreateInfo &info) {
        auto handle = impl_->create_resource<WindowData>(info);
        if (!handle) return std::unexpected(handle.error());
        const Window window{impl_.get(), *handle};
        store_handle(window.data().window, *handle);
        return window;
    }
    void Device::destroy_window(Window win)
    {
        impl_->require(!impl_->recording, "Resources can't be destroyed inside submit()");
        WindowData* data = impl_->pool<WindowData>().get(win.handle_);
        if (!data) return;

        data->deinit(*impl_);
        impl_->pool<WindowData>().destroy(win.handle_);
    }

    std::expected<Image, Image::Error> Device::create_image(const Image::CreateInfo &info) {
        auto handle = impl_->create_resource<ImageData>(info);
        if (!handle) return std::unexpected(handle.error());

        Image image{impl_.get(), *handle};
        if (!is_depth_format(info.format))
            impl_->bindless.set_image(impl_->device, image.index(), image.data().view);
        impl_->submit([&](Commands& cmd) { cmd.prepare(image.data()); });
        return image;
    }
    void Device::destroy_image(Image image)
    {
        impl_->destroy_resource(image.handle_);
    }

    std::expected<ComputePipeline, PipelineError> Device::create_compute_pipeline(const ComputePipeline::CreateInfo& info) {
        auto handle = impl_->create_resource<PipelineData>(info);
        if (!handle) return std::unexpected(handle.error());
        return ComputePipeline{impl_.get(), *handle};
    }
    void Device::destroy_pipeline(ComputePipeline pipeline)
    {
        impl_->destroy_resource(pipeline.handle_);
    }

    std::expected<GraphicsPipeline, PipelineError> Device::create_graphics_pipeline(const GraphicsPipeline::CreateInfo& info) {
        auto handle = impl_->create_resource<PipelineData>(info);
        if (!handle) return std::unexpected(handle.error());
        return GraphicsPipeline{impl_.get(), *handle};
    }
    void Device::destroy_pipeline(GraphicsPipeline pipeline) { impl_->destroy_resource(pipeline.handle_); }

#pragma endregion

    void Device::reload_shaders()
    {
        impl_->require(!impl_->recording, "reload_shaders() can't be called inside submit()");
        const auto now = std::chrono::steady_clock::now();
        if (now - impl_->last_reload_check < std::chrono::milliseconds(200)) return;
        impl_->last_reload_check = now;

        impl_->pool<PipelineData>().for_each_alive([&](PipelineData& data) {
            if (data.files_changed()) data.reload(*impl_);
        });
    }

    std::expected<SliceBase, BufferError> Device::create_buffer_bytes(uint64_t count, uint64_t element_size)
    {
        if (count > UINT64_MAX / element_size) return std::unexpected(BufferError{BufferErrorCode::INVALID_SIZE});

        auto handle = impl_->create_resource<BufferData>(BufferData::CreateInfo{ .size = count * element_size });
        if (!handle) return std::unexpected(handle.error());
        return SliceBase{impl_.get(), *handle, 0, count * element_size};
    }
    void Device::destroy_buffer_bytes(const SliceBase& buffer) { impl_->destroy_resource(buffer.handle_); }


    Device::Device(std::unique_ptr<DeviceImpl> impl) : impl_(std::move(impl)) { }


    Device::~Device() = default;
    Device::Device(Device&&) noexcept = default;
    Device& Device::operator=(Device&&) noexcept = default;
}
