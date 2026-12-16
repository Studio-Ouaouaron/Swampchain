#include "bindless.hpp"
#include "device_impl.hpp"

namespace swamp {
    void Bindless::init(DeviceImpl& device, uint32_t image_count)
    {
        // Binding 0: every image, as an array.
        const VkDescriptorSetLayoutBinding binding = {
            .binding         = 0,
            .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .descriptorCount = image_count,
            .stageFlags      = VK_SHADER_STAGE_ALL,
        };
        // Entries may be empty, and changed while the set is in use.
        const VkDescriptorBindingFlags flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT
                                             | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT
                                             | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
        const VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info = {
            .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .bindingCount  = 1,
            .pBindingFlags = &flags,
        };
        const VkDescriptorSetLayoutCreateInfo set_info = {
            .sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .pNext        = &flags_info,
            .flags        = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
            .bindingCount = 1,
            .pBindings    = &binding,
        };
        device.check(vkCreateDescriptorSetLayout(device.device, &set_info, nullptr, &set_layout), "vkCreateDescriptorSetLayout");

        const VkDescriptorPoolSize size = { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, image_count };
        const VkDescriptorPoolCreateInfo pool_info = {
            .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .flags         = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
            .maxSets       = 1,
            .poolSizeCount = 1,
            .pPoolSizes    = &size,
        };
        device.check(vkCreateDescriptorPool(device.device, &pool_info, nullptr, &pool), "vkCreateDescriptorPool");

        const VkDescriptorSetAllocateInfo allocate_info = {
            .sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
            .descriptorPool     = pool,
            .descriptorSetCount = 1,
            .pSetLayouts        = &set_layout,
        };
        device.check(vkAllocateDescriptorSets(device.device, &allocate_info, &set), "vkAllocateDescriptorSets");

        const VkPushConstantRange push_range = { VK_SHADER_STAGE_ALL, 0, kPushConstantSize };
        const VkPipelineLayoutCreateInfo layout_info = {
            .sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            .setLayoutCount         = 1,
            .pSetLayouts            = &set_layout,
            .pushConstantRangeCount = 1,
            .pPushConstantRanges    = &push_range,
        };
        device.check(vkCreatePipelineLayout(device.device, &layout_info, nullptr, &pipeline_layout), "vkCreatePipelineLayout");
    }

    void Bindless::deinit(VkDevice device)
    {
        vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
        vkDestroyDescriptorPool(device, pool, nullptr); // also frees the set
        vkDestroyDescriptorSetLayout(device, set_layout, nullptr);
    }

    void Bindless::set_image(VkDevice device, uint32_t index, VkImageView view)
    {
        const VkDescriptorImageInfo image = {
            .imageView   = view,
            .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
        };
        const VkWriteDescriptorSet write = {
            .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet          = set,
            .dstBinding      = 0,
            .dstArrayElement = index,
            .descriptorCount = 1,
            .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
            .pImageInfo      = &image,
        };
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
    }
}