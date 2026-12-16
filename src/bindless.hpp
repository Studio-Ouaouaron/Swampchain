#pragma once
#include <volk.h>

namespace swamp
{
    struct DeviceImpl;

    /// The one descriptor set and pipeline layout shared by every shader.
    struct Bindless
    {
        static constexpr uint32_t kPushConstantSize = 128; ///< Guaranteed by Vulkan.

        void init(DeviceImpl& device, uint32_t image_count);
        void deinit(VkDevice device);
        void set_image(VkDevice device, uint32_t index, VkImageView view);
        void set_error_buffer(VkDevice device, VkBuffer buffer);

        VkDescriptorSetLayout set_layout      = VK_NULL_HANDLE;
        VkDescriptorPool      pool            = VK_NULL_HANDLE;
        VkDescriptorSet       set             = VK_NULL_HANDLE;
        VkPipelineLayout      pipeline_layout = VK_NULL_HANDLE;
    };
}