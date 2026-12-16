#include "Image_impl.hpp"
#include "device_impl.hpp"
#include "resource_impl.hpp"

namespace swamp {
    template class Resource<ImageData>;

    static VkFormat to_vulkan(Format format)
    {
        switch (format)
        {
            case Format::RGBA8:   return VK_FORMAT_R8G8B8A8_UNORM;
            case Format::RGBA16F: return VK_FORMAT_R16G16B16A16_SFLOAT;
        }
        return VK_FORMAT_UNDEFINED;
    }

    std::expected<void, ImageData::Error> ImageData::init(DeviceImpl& device, const Image::CreateInfo& info)
    {
        if (info.width == 0 || info.height == 0)
            return std::unexpected(Error{Error::Code::INVALID_SIZE});

        extent = { info.width, info.height };
        const VkFormat format = to_vulkan(info.format);

        const VkImageCreateInfo image_info = {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = VK_IMAGE_TYPE_2D,
            .format      = format,
            .extent      = { info.width, info.height, 1 },
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage       = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
                         | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        };
        const VmaAllocationCreateInfo allocation_info = { .usage = VMA_MEMORY_USAGE_AUTO };
        if (vmaCreateImage(device.allocator, &image_info, &allocation_info, &image, &allocation, nullptr) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::IMAGE_CREATION_FAILED});

        const VkImageViewCreateInfo view_info = {
            .sType            = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image            = image,
            .viewType         = VK_IMAGE_VIEW_TYPE_2D,
            .format           = format,
            .subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 },
        };
        if (vkCreateImageView(device.device, &view_info, nullptr, &view) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::IMAGE_CREATION_FAILED});

        return {};
    }

    void ImageData::deinit(DeviceImpl& device)
    {
        if (!image) return;
        vkDeviceWaitIdle(device.device); // temporary: the GPU may still be using it TODO: deletion queue

        vkDestroyImageView(device.device, view, nullptr);
        vmaDestroyImage(device.allocator, image, allocation);
        view       = VK_NULL_HANDLE;
        image      = VK_NULL_HANDLE;
        allocation = VK_NULL_HANDLE;
    }
}