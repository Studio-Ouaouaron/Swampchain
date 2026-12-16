#include "swampchain/Commands.h"
#include "device_impl.hpp"


namespace swamp
{
    static void transition(VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to,
                           VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT)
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
            .subresourceRange = { aspect, 0, 1, 0, 1 },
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
        device_.require(!in_graphics_, "Only drawing is allowed inside graphics()");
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
        transition(slot_.cmd, data.image, data.layout, VK_IMAGE_LAYOUT_GENERAL, data.aspect);
        data.layout = VK_IMAGE_LAYOUT_GENERAL;
    }

    void Commands::clear(const Image& image, const Color& color)
    {
        ImageData& data = image.data();
        device_.require(!is_depth_format(data.format), "clear() is for colors: clear a depth image in graphics()");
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
        device_.require(!is_depth_format(source.format), "A depth image can't be presented");

        const std::optional<uint32_t> index = target.acquire(device_);
        if (!index) return; // minimized: nothing to show
        for (const auto& present : slot_.presents)
            device_.require(present.window != &target, "A window can only be presented once per submit()");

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

    void ComputePass::barrier() { commands_.barrier(); }

    void
    ComputePass::push_bytes(std::span<const std::byte> bytes)
    {
        vkCmdPushConstants(commands_.slot_.cmd, commands_.device_.bindless.pipeline_layout,
                           VK_SHADER_STAGE_ALL, 0, static_cast<uint32_t>(bytes.size()), bytes.data());
    }

    void
    ComputePass::dispatch(uint32_t x, uint32_t y, uint32_t z)
    {
        commands_.device_.require(pipeline_, "Call bind() before dispatch()");
        const VkExtent3D group = pipeline_->group_size;
        vkCmdDispatch(commands_.slot_.cmd,
                      (x + group.width  - 1) / group.width,
                      (y + group.height - 1) / group.height,
                      (z + group.depth  - 1) / group.depth);
    }

        Commands::TempBytes Commands::alloc_temp_bytes(uint64_t count, uint64_t element_size, uint64_t align)
    {
        device_.require(count > 0, "alloc_temp() and upload() need at least one element");
        device_.require(count <= UINT64_MAX / 2 / element_size, "alloc_temp() is too large");
        const uint64_t size = count * element_size;
        align = std::max<uint64_t>(align, 16);

        auto& buffers = device_.pool<BufferData>();
        uint64_t offset = (slot_.temp_offset + align - 1) / align * align;

        // Full, or no block yet: add one.
        if (slot_.temp_blocks.empty() || offset + size > buffers.get(slot_.temp_blocks.back())->size)
        {
            slot_.temp_blocks.push_back(device_.acquire_temp_block(size));
            offset = 0;
        }
        slot_.temp_offset = offset + size;

        const Handle<BufferData> block = slot_.temp_blocks.back();
        return { SliceBase{&device_, block, offset, size}, buffers.get(block)->mapped + offset };
    }

    void Commands::copy_bytes(const SliceBase& from, const SliceBase& to)
    {
        device_.require(from.size_ == to.size_, "copy() needs two parts of the same size");
        if (from.size_ == 0) return;
        device_.require(!(from.handle_ == to.handle_) || from.offset_ + from.size_ <= to.offset_ || to.offset_ + to.size_ <= from.offset_,
                "copy() can't overlap inside the same buffer");

        barrier();
        const VkBufferCopy region = { from.offset_, to.offset_, from.size_ };
        vkCmdCopyBuffer(slot_.cmd, from.data().buffer, to.data().buffer, 1, &region);
    }

    std::shared_ptr<ReadbackData> Commands::read_bytes(const SliceBase& from)
    {
        device_.require(from.size_ > 0, "read() needs at least one element");

        auto result = std::make_shared<ReadbackData>(&device_);
        const bool ok = result->buffer.init(device_, { .size = from.size_, .memory = Memory::READBACK }).has_value();
        device_.require(ok, "Out of memory for read()");

        barrier();
        const VkBufferCopy region = { from.offset_, 0, from.size_ };
        vkCmdCopyBuffer(slot_.cmd, from.data().buffer, result->buffer.buffer, 1, &region);
        slot_.readbacks.push_back(result);
        return result;
    }


    void Commands::graphics(std::string_view /*name*/, const Targets& targets, const std::function<void(GraphicsPass&)>& record)
    {
        device_.require(!targets.colors.empty() || targets.depth, "graphics() needs at least one target");
        barrier(); // wait for the previous work

        const VkExtent3D size = (targets.colors.empty() ? targets.depth->image : targets.colors[0].image).data().extent;

        const auto attachment = [&](const Image& image, bool is_depth, bool clear, VkClearValue value) {
            const ImageData& data = image.data();
            device_.require(is_depth_format(data.format) == is_depth, "graphics(): wrong kind of image for this target");
            device_.require(data.extent.width == size.width && data.extent.height == size.height && data.extent.depth == 1,
                            "graphics(): all targets must be 2D and have the same size");
            return VkRenderingAttachmentInfo{
                .sType       = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
                .imageView   = data.view,
                .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
                .loadOp      = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD,
                .storeOp     = VK_ATTACHMENT_STORE_OP_STORE,
                .clearValue  = value,
            };
        };

        std::vector<VkRenderingAttachmentInfo> colors;
        for (const ColorTarget& target : targets.colors)
        {
            const Color c = target.clear.value_or(Color{});
            colors.push_back(attachment(target.image, false, target.clear.has_value(),
                                        { .color = { .float32 = { c.r, c.g, c.b, c.a } } }));
        }
        VkRenderingAttachmentInfo depth = {};
        if (targets.depth)
            depth = attachment(targets.depth->image, true, targets.depth->clear.has_value(),
                               { .depthStencil = { targets.depth->clear.value_or(1.0f), 0 } });

        const VkRect2D area = { {0, 0}, { size.width, size.height } };
        const VkRenderingInfo info = {
            .sType                = VK_STRUCTURE_TYPE_RENDERING_INFO,
            .renderArea           = area,
            .layerCount           = 1,
            .colorAttachmentCount = static_cast<uint32_t>(colors.size()),
            .pColorAttachments    = colors.data(),
            .pDepthAttachment     = targets.depth ? &depth : nullptr,
        };
        const VkViewport viewport = { 0, 0, static_cast<float>(size.width), static_cast<float>(size.height), 0, 1 };

        vkCmdBeginRendering(slot_.cmd, &info);
        vkCmdSetViewport(slot_.cmd, 0, 1, &viewport);
        vkCmdSetScissor(slot_.cmd, 0, 1, &area);
        vkCmdBindDescriptorSets(slot_.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, device_.bindless.pipeline_layout,
                                0, 1, &device_.bindless.set, 0, nullptr);
        GraphicsPass pass{*this, targets};
        in_graphics_ = true;
        record(pass);
        in_graphics_ = false;
        vkCmdEndRendering(slot_.cmd);
    }

    void Commands::draw_indirect(const SliceBase& draws, uint32_t count)
    {
        vkCmdDrawIndirect(slot_.cmd, draws.data().buffer, draws.offset_, count, sizeof(DrawArgs));
    }

    Format Commands::format_of(const Image& image) { return image.data().format; }

    void GraphicsPass::bind(const GraphicsPipeline& pipeline)
    {
        pipeline_ = &pipeline.data();

        // Vulkan needs the pipeline and the images to agree on the formats.
        const auto& info = *pipeline_->graphics;
        bool same = info.color_formats.size() == targets_.colors.size()
                 && info.depth_format.has_value() == targets_.depth.has_value();
        for (std::size_t i = 0; same && i < info.color_formats.size(); ++i)
            same = info.color_formats[i] == commands_.format_of(targets_.colors[i].image);
        if (same && targets_.depth)
            same = *info.depth_format == commands_.format_of(targets_.depth->image);
        commands_.device_.require(same, "The targets of graphics() don't match the formats of " + pipeline_->file.filename().string());

        vkCmdBindPipeline(commands_.slot_.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_->pipeline);
    }

    void GraphicsPass::push_bytes(std::span<const std::byte> bytes)
    {
        vkCmdPushConstants(commands_.slot_.cmd, commands_.device_.bindless.pipeline_layout,
                           VK_SHADER_STAGE_ALL, 0, static_cast<uint32_t>(bytes.size()), bytes.data());
    }

    void GraphicsPass::draw(uint32_t vertex_count, uint32_t instance_count)
    {
        commands_.device_.require(pipeline_, "Call bind() before draw()");
        vkCmdDraw(commands_.slot_.cmd, vertex_count, instance_count, 0, 0);
    }

    void GraphicsPass::draw_indirect(const Slice<DrawArgs>& draws)
    {
        commands_.device_.require(pipeline_, "Call bind() before draw_indirect()");
        commands_.draw_indirect(draws, static_cast<uint32_t>(draws.size()));
    }
}
