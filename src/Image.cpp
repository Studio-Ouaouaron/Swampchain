#include "Image_impl.hpp"
#include "device_impl.hpp"
#include "resource_impl.hpp"

namespace swamp {
    template class Resource<ImageData>;

    VkFormat to_vulkan(Format format)
    {
        switch (format)
        {
            case Format::RGBA8:   return VK_FORMAT_R8G8B8A8_UNORM;
            case Format::RGBA16F: return VK_FORMAT_R16G16B16A16_SFLOAT;
            case Format::RGBA32F: return VK_FORMAT_R32G32B32A32_SFLOAT;
            case Format::RG16F:   return VK_FORMAT_R16G16_SFLOAT;
            case Format::R8:      return VK_FORMAT_R8_UNORM;
            case Format::R16F:    return VK_FORMAT_R16_SFLOAT;
            case Format::R32F:    return VK_FORMAT_R32_SFLOAT;
            case Format::R32U:    return VK_FORMAT_R32_UINT;
            case Format::R8U:     return VK_FORMAT_R8_UINT;
            case Format::R16U:    return VK_FORMAT_R16_UINT;
            case Format::RG16U:   return VK_FORMAT_R16G16_UINT;
            case Format::RGBA8U:  return VK_FORMAT_R8G8B8A8_UINT;
            case Format::D32F: return VK_FORMAT_D32_SFLOAT;
        }
        return VK_FORMAT_UNDEFINED;
    }

    static bool is_uint_format(Format format)
    {
        switch (format)
        {
            case Format::R8U:
            case Format::R16U:
            case Format::R32U:
            case Format::RG16U:
            case Format::RGBA8U: return true;
            default:             return false;
        }
    }

    std::expected<void, ImageData::Error> ImageData::init(DeviceImpl& device, const Image::CreateInfo& info)
    {
        if (info.width == 0 || info.height == 0 || info.depth == 0)
            return std::unexpected(Error{Error::Code::INVALID_SIZE});

        extent = { info.width, info.height, info.depth };
        format = info.format;
        const VkFormat vk_format = to_vulkan(info.format);
        const bool is_3d = info.depth > 1;
        const bool is_depth = is_depth_format(info.format);
        aspect = is_depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;

        VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        if (is_depth) usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
        else          usage |= VK_IMAGE_USAGE_STORAGE_BIT;
        if (!is_depth && !is_3d) usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;


        const VkImageCreateInfo image_info = {
            .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType   = is_3d ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D,
            .format      = vk_format,

            .extent      = extent,
            .mipLevels   = 1,
            .arrayLayers = 1,
            .samples     = VK_SAMPLE_COUNT_1_BIT,
            .tiling      = VK_IMAGE_TILING_OPTIMAL,
            .usage        = usage,
        };
        const VmaAllocationCreateInfo allocation_info = { .usage = VMA_MEMORY_USAGE_AUTO };
        if (vmaCreateImage(device.allocator, &image_info, &allocation_info, &image, &allocation, nullptr) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::IMAGE_CREATION_FAILED});

        const VkImageViewCreateInfo view_info = {
            .sType            = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image            = image,
            .viewType         = is_3d ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D,
            .format           = vk_format,
            .subresourceRange = { aspect, 0, 1, 0, 1 },
        };
        if (vkCreateImageView(device.device, &view_info, nullptr, &view) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::IMAGE_CREATION_FAILED});

        return {};
    }

    void ImageData::deinit(DeviceImpl& device)
    {
        if (!image) return;

        vkDestroyImageView(device.device, view, nullptr);
        vmaDestroyImage(device.allocator, image, allocation);
        view       = VK_NULL_HANDLE;
        image      = VK_NULL_HANDLE;
        allocation = VK_NULL_HANDLE;
    }

    uint32_t Image::index_for(bool is_uint, bool is_3d) const
    {
        const ImageData& d = data();
        device_->require(!is_depth_format(d.format), "Depth images can't be used as Image2D or Image3D");
        const bool image_is_uint = is_uint_format(d.format);
        const bool image_is_3d   = d.extent.depth > 1; // needs VkExtent3D

        if (image_is_uint != is_uint || image_is_3d != is_3d)
        {
            const auto name = [](bool uint, bool three_d) {
                return std::format("Image{}D<{}>", three_d ? 3 : 2, uint ? "uint32_t" : "float");
            };
            device_->report(Severity::Error, std::format("The shader expects an {}, but this image is an {}",
                                                         name(is_uint, is_3d), name(image_is_uint, image_is_3d)));
            std::abort();
        }
        return index();
    }
}