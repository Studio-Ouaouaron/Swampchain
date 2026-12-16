#include "bindless.hpp"
#include "device_impl.hpp"

namespace swamp {
    void Bindless::init(DeviceImpl& device, uint32_t image_count)
    {
        const VkDescriptorSetLayoutBinding bindings[] = {
            { // every image, as an array
                .binding         = 0,
                .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                .descriptorCount = image_count,
                .stageFlags      = VK_SHADER_STAGE_ALL,
            },
            { // errors found by shaders, only filled in debug
                .binding         = 1,
                .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                .descriptorCount = 1,
                .stageFlags      = VK_SHADER_STAGE_ALL,
            },
        };
        const VkDescriptorBindingFlags flags[] = {
            // Entries may be empty, and changed while the set is in use.
            VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT
                | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT,
            VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT,
        };
        const VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info = {
            .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .bindingCount  = 2,
            .pBindingFlags = flags,
        };
        const VkDescriptorSetLayoutCreateInfo set_info = {
            .sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
            .pNext        = &flags_info,
            .flags        = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
            .bindingCount = 2,
            .pBindings    = bindings,
        };
        device.check(vkCreateDescriptorSetLayout(device.device, &set_info, nullptr, &set_layout), "vkCreateDescriptorSetLayout");

        const VkDescriptorPoolSize sizes[] = {
            { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, image_count },
            { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 },
        };
        const VkDescriptorPoolCreateInfo pool_info = {
            .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .flags         = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
            .maxSets       = 1,
            .poolSizeCount = 2,
            .pPoolSizes    = sizes,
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

    void Bindless::set_error_buffer(VkDevice device, VkBuffer buffer)
    {
        const VkDescriptorBufferInfo info = { buffer, 0, VK_WHOLE_SIZE };
        const VkWriteDescriptorSet write = {
            .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstSet          = set,
            .dstBinding      = 1,
            .descriptorCount = 1,
            .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pBufferInfo     = &info,
        };
        vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
    }
}