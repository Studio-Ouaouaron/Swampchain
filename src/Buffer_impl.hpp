#pragma once
#include <expected>
#include <string_view>
#include <vk_mem_alloc.h>

#include "swampchain/Buffer.h"
#include "swampchain/Ticket.h"

namespace swamp {
    enum class Memory { GPU, UPLOAD, READBACK };

    struct BufferData
    {
        using Error = BufferError;
        static constexpr std::string_view kName = "Buffer";

        struct CreateInfo { uint64_t size = 0; Memory memory = Memory::GPU; };
        std::expected<void, Error> init(DeviceImpl& device, const CreateInfo& info);
        void deinit(DeviceImpl& device);
        void destroy(DeviceImpl& device); ///< Like deinit(), without waiting for the GPU.

        VkBuffer      buffer     = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        uint64_t      size       = 0;       ///< In bytes.
        uint64_t      address    = 0;       ///< On the GPU.
        std::byte*    mapped     = nullptr; ///< On the CPU, if it can access it.
    };

    /// Shared by the user's Readback and the command slot, so it lives until both are done with it.
    struct ReadbackData
    {
        explicit ReadbackData(DeviceImpl* d) : device(d) {}
        ReadbackData(const ReadbackData&) = delete;
        ReadbackData& operator=(const ReadbackData&) = delete;
        ~ReadbackData() { buffer.destroy(*device); }

        DeviceImpl* device;
        BufferData  buffer;
        Ticket      ticket;
        bool        submitted = false;
    };
}