#include <format>

#include "Buffer_impl.hpp"
#include "device_impl.hpp"
#include "resource_impl.hpp"

namespace swamp {
    template class Resource<BufferData>;

    uint64_t SliceBase::address() const { return data().address + offset_; }

    SliceBase SliceBase::part(uint64_t first, uint64_t count, uint64_t element_size) const
    {
        const uint64_t total = size_ / element_size;
        device_->require(first <= total && count <= total - first,
            std::format("slice({}, {}) is outside of a buffer of {} elements", first, count, total));
        return { device_, handle_, offset_ + first * element_size, count * element_size };
    }

    std::expected<void, BufferError> BufferData::init(DeviceImpl& device, const CreateInfo& info)
    {
        if (info.size == 0) return std::unexpected(Error{Error::Code::INVALID_SIZE});

        const VkBufferCreateInfo buffer_info = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size  = info.size,
            .usage = VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT
                   | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT
                   | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        };

        VmaAllocationCreateInfo allocation_info = { .usage = VMA_MEMORY_USAGE_AUTO };
        if (info.memory == Memory::UPLOAD)
            allocation_info.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT;
        if (info.memory == Memory::READBACK)
            allocation_info.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT;
        if (info.memory != Memory::GPU)
            allocation_info.requiredFlags = VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

        VmaAllocationInfo result;
        if (vmaCreateBuffer(device.allocator, &buffer_info, &allocation_info, &buffer, &allocation, &result) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::BUFFER_CREATION_FAILED});

        const VkBufferDeviceAddressInfo address_info = {
            .sType  = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = buffer,
        };
        size    = info.size;
        mapped  = static_cast<std::byte*>(result.pMappedData);
        address = vkGetBufferDeviceAddress(device.device, &address_info);
        return {};
    }

    void BufferData::deinit(DeviceImpl& device)
    {
        if (!buffer) return;
        vkDeviceWaitIdle(device.device); // TODO: deletion queue
        destroy(device);
    }

    void BufferData::destroy(DeviceImpl& device)
    {
        if (buffer) vmaDestroyBuffer(device.allocator, buffer, allocation);
        *this = {};
    }

    bool readback_ready(const ReadbackData& data) { return data.submitted && data.ticket.is_done(); }

    std::span<const std::byte> readback_wait(const ReadbackData& data)
    {
        data.device->require(data.submitted, "Readback::get() must be called after submit(), not inside it");
        data.ticket.wait();
        return { data.buffer.mapped, data.buffer.size };
    }
}