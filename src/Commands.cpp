#include "swampchain/Commands.h"
#include "device_impl.hpp"


namespace swamp
{
    static void transition(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to)
    {
       const VkImageMemoryBarrier2 barrier = {
            .sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask        = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .srcAccessMask       = VK_ACCESS_2_MEMORY_WRITE_BIT,
            .dstStageMask        = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask       = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
            .oldLayout           = from,
            .newLayout           = to,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image               = image,
            .subresourceRange    = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 },
        };
        const VkDependencyInfo info = {
            .sType                   = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers    = &barrier,
        };
        vkCmdPipelineBarrier2(cmd, &info);
    }

    void Commands::barrier()
    {
        const VkMemoryBarrier2 barrier = {
            .sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
            .dstStageMask  = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        };
        const VkDependencyInfo info = {
            .sType              = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .memoryBarrierCount = 1,
            .pMemoryBarriers    = &barrier,
        };
        vkCmdPipelineBarrier2(slot_.cmd, &info);
    }

    void Commands::prepare(ImageData& data)
    {
        if (data.layout == VK_IMAGE_LAYOUT_GENERAL) return;
        transition(slot_.cmd, data.image, data.layout, VK_IMAGE_LAYOUT_GENERAL);
        data.layout = VK_IMAGE_LAYOUT_GENERAL;
    }

    void Commands::clear(const Image& image, const Color& color)
    {
        ImageData& data = image.data();
        barrier();
        prepare(data);

        const VkClearColorValue value = { .float32 = { color.r, color.g, color.b, color.a } };
        const VkImageSubresourceRange range = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
        vkCmdClearColorImage(slot_.cmd, data.image, VK_IMAGE_LAYOUT_GENERAL, &value, 1, &range);
    }

    void Commands::present(const Window& window, const Image& image)
    {
        WindowData& target = window.data();
        ImageData&  source = image.data();

        const std::optional<uint32_t> index = target.acquire(device_);
        if (!index) return; // minimized: nothing to show

        barrier();
        prepare(source);

        const VkImage swapchain_image = target.images[*index];
        transition(slot_.cmd, swapchain_image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        const VkImageSubresourceLayers layers = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
        const VkImageBlit2 region = {
            .sType          = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
            .srcSubresource = layers,
            .srcOffsets     = { {}, { static_cast<int32_t>(source.extent.width), static_cast<int32_t>(source.extent.height), 1 } },
            .dstSubresource = layers,
            .dstOffsets     = { {}, { static_cast<int32_t>(target.extent.width), static_cast<int32_t>(target.extent.height), 1 } },
        };
        const VkBlitImageInfo2 info = {
            .sType          = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
            .srcImage       = source.image,
            .srcImageLayout = VK_IMAGE_LAYOUT_GENERAL,
            .dstImage       = swapchain_image,
            .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .regionCount    = 1,
            .pRegions       = &region,
            .filter         = VK_FILTER_LINEAR,
        };
        vkCmdBlitImage2(slot_.cmd, &info);

        transition(slot_.cmd, swapchain_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        slot_.presents.push_back({ &target, *index });
    }

    void
    Commands::compute(std::string_view /*name*/, const std::function<void(ComputePass&)>& record)
    {
        barrier();

        vkCmdBindDescriptorSets(slot_.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, device_.bindless.pipeline_layout,
                                0, 1, &device_.bindless.set, 0, nullptr);
        ComputePass pass{*this};
        record(pass);
    }

    void
    ComputePass::bind(const ComputePipeline& pipeline)
    {
        pipeline_ = &pipeline.data();
        vkCmdBindPipeline(commands_.slot_.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline_->pipeline);
    }

    void
    ComputePass::push_bytes(std::span<const std::byte> bytes)
    {
        vkCmdPushConstants(commands_.slot_.cmd, commands_.device_.bindless.pipeline_layout,
                           VK_SHADER_STAGE_ALL, 0, static_cast<uint32_t>(bytes.size()), bytes.data());
    }

    void
    ComputePass::dispatch(uint32_t x, uint32_t y, uint32_t z)
    {
        const VkExtent3D group = pipeline_->group_size;
        vkCmdDispatch(commands_.slot_.cmd,
                      (x + group.width  - 1) / group.width,
                      (y + group.height - 1) / group.height,
                      (z + group.depth  - 1) / group.depth);
    }
}
