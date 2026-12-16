#pragma once
#include <expected>
#include <string_view>
#include <volk.h>
#include <vk_mem_alloc.h>

#include "swampchain/Image.h"

namespace swamp {
    VkFormat to_vulkan(Format format);
    inline bool is_depth_format(Format format) { return format == Format::D32F; }
    struct ImageData
    {
        using Error = Image::Error;
        static constexpr std::string_view kName = "Image";

        std::expected<void, Error> init(DeviceImpl& device, const Image::CreateInfo& info);
        void deinit(DeviceImpl& device);

        VkImage       image      = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkImageView   view       = VK_NULL_HANDLE;
        VkImageAspectFlags aspect     = VK_IMAGE_ASPECT_COLOR_BIT;
        VkExtent3D    extent{};
        Format        format = Format::RGBA8;
        VkImageLayout layout     = VK_IMAGE_LAYOUT_UNDEFINED; ///< Becomes GENERAL at first use.
    };
}