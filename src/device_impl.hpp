#pragma once
#include <deque>
#include <volk.h>
#include <vk_mem_alloc.h>
#include <functional>

#include "Buffer_impl.hpp"
#include "bindless.hpp"
#include "swampchain/device.h"
#include "GenerationnalPool.h"
#include "Image_impl.hpp"
#include "Pipeline_impl.hpp"
#include "ShaderErrors.hpp"
#include "Window_impl.hpp"


namespace swamp {
    struct CommandSlot
    {
        VkCommandPool   pool   = VK_NULL_HANDLE;
        VkCommandBuffer cmd    = VK_NULL_HANDLE;
        std::uint64_t   ticket = 0;

        struct Present { WindowData* window; uint32_t image; };
        std::vector<Present> presents;

        std::vector<Handle<BufferData>> temp_blocks; ///< Memory for alloc_temp(), given back when the slot is reused.
        uint64_t temp_offset = 0;                    ///< In the last block.
        std::vector<std::shared_ptr<ReadbackData>> readbacks; ///< Keeps them alive until the GPU is done.
    };

    /// Internal state as to not expose vulkan directly to the library user.
    struct DeviceImpl
    {
        inline static bool exists = false; /// Only one device may exist at a time.

        bool sdl_initialized{false};
        VkInstance instance                      = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT debug_messenger = VK_NULL_HANDLE;
        std::function<void(Severity, std::string_view)> message_handler; ///< Error handler for validation layers.

        VkPhysicalDevice physical_device         = VK_NULL_HANDLE;
        VkDevice device                          = VK_NULL_HANDLE;
        VmaAllocator allocator = VK_NULL_HANDLE;

        VkSemaphore timeline = VK_NULL_HANDLE;
        uint64_t last_value  = 0;

        std::pmr::deque<CommandSlot> command_slots;
        CommandSlot& acquire_command_slot();

        std::chrono::steady_clock::time_point last_reload_check{};

        static constexpr std::uint64_t kMaxPendingSubmits = 16;
        Ticket submit(const std::function<void(Commands&)>& record);

        struct QueueEntry
        {
            uint32_t queue_family_index{0};
            VkQueue queue{VK_NULL_HANDLE};
        };

        QueueEntry main_queue;

        /// Created objects.
        std::tuple<
            GenerationalPool<WindowData>,
            GenerationalPool<ImageData>,
            GenerationalPool<PipelineData>,
            GenerationalPool<BufferData>
        > pools;

        uint64_t temp_block_size;
        std::vector<Handle<BufferData>> free_temp_blocks;
        Handle<BufferData> acquire_temp_block(uint64_t size);
        bool debug = false;
        ShaderErrors shader_errors;

        Bindless bindless;

        explicit DeviceImpl(const Device::CreateInfo& create_info)
            : pools{create_info.window_cap, create_info.image_cap, create_info.pipeline_cap, create_info.buffer_cap}, temp_block_size(create_info.temp_block_size), debug(create_info.enable_validation)
        {
            exists = true;
        }

        template <class Data>
        GenerationalPool<Data>& pool() { return std::get<GenerationalPool<Data>>(pools); }

        template <class Data>
        void cleanup_pool(GenerationalPool<Data>& pool)
        {
            std::size_t leaked = 0;
            pool.for_each_alive([&](Data& data) {
                data.deinit(*this);
                ++leaked;
            });

            if (leaked > 0 && message_handler)
                message_handler(Severity::Warning,
                    std::format("{} {}(s) not destroyed before the device", leaked, Data::kName));
        }

        ~DeviceImpl()
        {
            if (device != VK_NULL_HANDLE) vkDeviceWaitIdle(device);
            shader_errors.check(*this);
            collect();
            for (CommandSlot& slot : command_slots) release_temp_memory(slot);
            for (const Handle<BufferData> block : free_temp_blocks) free_temp_block(block);
            std::apply([&](auto&... pool) { (cleanup_pool(pool), ...); }, pools);

            exists = false;

            for (const CommandSlot& slot : command_slots)
            {
                vkDestroyCommandPool(device, slot.pool, nullptr);
            }
            command_slots.clear();

            if (device != VK_NULL_HANDLE) bindless.deinit(device);
            shader_errors.deinit(*this);
            if (timeline != VK_NULL_HANDLE) vkDestroySemaphore(device, timeline, nullptr);
            if (allocator != VK_NULL_HANDLE) vmaDestroyAllocator(allocator);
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
            if (!handle && !graveyard.empty())
            {
                Ticket{this, last_value}.wait();
                collect();
                handle = resources.create();
            }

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

        /// The handle becomes invalid now, the object is destroyed once the GPU is done with it.
        template <class Data>
        void destroy_resource(Handle<Data> handle)
        {
            require(!recording, "Resources can't be destroyed inside submit()");
            if (!pool<Data>().valid(handle)) return;

            pool<Data>().retire(handle);
            when_unused([this, index = handle.index] {
                pool<Data>().retired(index).deinit(*this);
                pool<Data>().release(index);
            });
        }

        struct Grave { std::uint64_t ticket; std::function<void()> destroy; };
        std::deque<Grave> graveyard;

        void when_unused(std::function<void()> destroy) { graveyard.push_back({ last_value, std::move(destroy) }); }

        void collect()
        {
            while (!graveyard.empty() && Ticket{this, graveyard.front().ticket}.is_done())
            {
                const Grave grave = std::move(graveyard.front());
                graveyard.pop_front();
                grave.destroy();
            }
        }


        void report(Severity severity, const std::string& message) const
        {
            if (message_handler) message_handler(severity, message);
            else std::fprintf(stderr, "swampchain: %s\n", message.c_str());
        }

        void check(VkResult result, std::string_view what) const
        {
            if (result == VK_SUCCESS) return;
            report(Severity::Error, std::format("{} failed (VkResult {})", what, static_cast<int>(result)));
            std::abort();
        }

        bool recording = false;
        void require(bool condition, const std::string& message) const
        {
            if (condition) return;
            report(Severity::Error, message);
            std::abort();
        }


        void free_temp_block(Handle<BufferData> block);
        void release_temp_memory(CommandSlot& slot);
    };



}