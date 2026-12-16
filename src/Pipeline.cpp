#include <optional>

#include "Pipeline_impl.hpp"
#include "device_impl.hpp"
#include "resource_impl.hpp"
#include "swampchain/slang.h"

namespace swamp {
    template class Resource<PipelineData>;

    /// Reads the workgroup size written in the shader, so the user never has to repeat it.
    static std::optional<VkExtent3D> find_group_size(std::span<const uint32_t> spirv)
    {
        constexpr uint32_t kOpExecutionMode = 16, kLocalSize = 17;

        for (std::size_t i = 5; i < spirv.size();) // the header is 5 words
        {
            const uint32_t opcode = spirv[i] & 0xFFFF;
            const uint32_t words  = spirv[i] >> 16;
            if (words == 0 || i + words > spirv.size()) break; // invalid file

            if (opcode == kOpExecutionMode && words >= 6 && spirv[i + 2] == kLocalSize)
                return VkExtent3D{ spirv[i + 3], spirv[i + 4], spirv[i + 5] };
            i += words;
        }
        return std::nullopt;
    }

    static std::vector<PipelineData::WatchedFile> watch(const std::vector<std::filesystem::path>& files)
    {
        std::vector<PipelineData::WatchedFile> result;
        for (const auto& path : files)
        {
            std::error_code error;
            result.push_back({ path, std::filesystem::last_write_time(path, error) });
        }
        return result;
    }

    std::expected<void, PipelineError> PipelineData::init(DeviceImpl& device, const ComputePipeline::CreateInfo& info)
    {
        if (info.file.empty()) return create_compute(device, info.spirv);
        file        = info.file;
        entry_point = info.entry_point;
        return build(device);
    }

    std::expected<void, PipelineError> PipelineData::init(DeviceImpl& device, const GraphicsPipeline::CreateInfo& info)
    {
        if (info.color_formats.empty() && !info.depth_format) return std::unexpected(Error{Error::Code::NO_TARGET});
        file     = info.file;
        graphics = info;
        return build(device);
    }

    std::expected<void, PipelineError> PipelineData::build(DeviceImpl& device)
    {
        if (device.debug) debug_id = device.shader_errors.add(file.filename().string());

        const auto compile = [&](const std::string& entry) {
            auto shader = compile_slang(file, entry, debug_id);
            if (shader) watched = watch(shader->files);
            else        device.report(Severity::Error, shader.error());
            return shader;
        };

        if (!graphics)
        {
            const auto shader = compile(entry_point);
            if (!shader) return std::unexpected(Error{Error::Code::COMPILATION_FAILED});
            return create_compute(device, shader->spirv);
        }

        const auto vertex = compile(graphics->vertex_entry);
        if (!vertex) return std::unexpected(Error{Error::Code::COMPILATION_FAILED});
        const auto fragment = compile(graphics->fragment_entry);
        if (!fragment) return std::unexpected(Error{Error::Code::COMPILATION_FAILED});
        return create_graphics(device, vertex->spirv, fragment->spirv);
    }

    void PipelineData::deinit(DeviceImpl& device)
    {
        device.shader_errors.remove(device, debug_id);
        debug_id = 0;

        vkDestroyPipeline(device.device, pipeline, nullptr);
        pipeline = VK_NULL_HANDLE;
    }

    bool PipelineData::files_changed()
    {
        bool changed = false;
        for (WatchedFile& watched_file : watched)
        {
            std::error_code error;
            const auto time = std::filesystem::last_write_time(watched_file.path, error);
            if (error || time == watched_file.time) continue; // some editors delete the file for an instant
            watched_file.time = time;
            changed = true;
        }
        return changed;
    }

    void PipelineData::reload(DeviceImpl& device)
    {
        PipelineData fresh;
        fresh.file        = file;
        fresh.entry_point = entry_point;
        fresh.graphics    = graphics;
        if (!fresh.build(device)) // reports what's wrong
        {
            fresh.deinit(device);
            return; // keep the old one
        }

        device.when_unused([&device, old_pipeline = pipeline, old_id = debug_id] {
            device.shader_errors.remove(device, old_id);
            vkDestroyPipeline(device.device, old_pipeline, nullptr);
        });
        *this = std::move(fresh);
        device.report(Severity::Info, "Reloaded " + file.string());
    }


    static VkCompareOp to_vulkan(Compare compare)
    {
        switch (compare)
        {
            case Compare::ALWAYS:        return VK_COMPARE_OP_ALWAYS;
            case Compare::LESS:          return VK_COMPARE_OP_LESS;
            case Compare::LESS_EQUAL:    return VK_COMPARE_OP_LESS_OR_EQUAL;
            case Compare::GREATER:       return VK_COMPARE_OP_GREATER;
            case Compare::GREATER_EQUAL: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        }
        return VK_COMPARE_OP_ALWAYS;
    }

    static VkPrimitiveTopology to_vulkan(Topology topology)
    {
        switch (topology)
        {
            case Topology::TRIANGLES:      return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
            case Topology::TRIANGLE_STRIP: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
            case Topology::LINES:          return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
            case Topology::POINTS:         return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        }
        return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    }

    static VkPipelineColorBlendAttachmentState to_vulkan(Blend blend)
    {
        return {
            .blendEnable         = blend != Blend::NONE,
            .srcColorBlendFactor = blend == Blend::ALPHA ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_ONE,
            .dstColorBlendFactor = blend == Blend::ALPHA ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE,
            .colorBlendOp        = VK_BLEND_OP_ADD,
            .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
            .dstAlphaBlendFactor = blend == Blend::ALPHA ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE,
            .alphaBlendOp        = VK_BLEND_OP_ADD,
            .colorWriteMask      = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
        };
    }

    std::expected<void, PipelineError>
    PipelineData::create_compute(DeviceImpl& device, std::span<const uint32_t> spirv)
    {
        const auto size = find_group_size(spirv);
        if (!size) return std::unexpected(Error{Error::Code::INVALID_SPIRV});
        group_size = *size;

        const VkShaderModuleCreateInfo module_info = {
            .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
            .codeSize = spirv.size_bytes(),
            .pCode    = spirv.data(),
        };
        VkShaderModule module = VK_NULL_HANDLE;
        if (vkCreateShaderModule(device.device, &module_info, nullptr, &module) != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::INVALID_SPIRV});

        const VkComputePipelineCreateInfo pipeline_info = {
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = {
                .sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .stage  = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = module,
                .pName  = "main",
            },
            .layout = device.bindless.pipeline_layout, // the same for every shader
        };
        const VkResult result = vkCreateComputePipelines(device.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline);
        vkDestroyShaderModule(device.device, module, nullptr); // no longer needed
        if (result != VK_SUCCESS)
            return std::unexpected(Error{Error::Code::PIPELINE_CREATION_FAILED});

        return {};
    }

    std::expected<void, PipelineError>
    PipelineData::create_graphics(DeviceImpl& device, std::span<const uint32_t> vertex, std::span<const uint32_t> fragment)
    {
        VkShaderModule modules[2] = {};
        const std::span<const uint32_t> codes[2] = { vertex, fragment };
        bool ok = true;
        for (int i = 0; i < 2; ++i)
        {
            const VkShaderModuleCreateInfo module_info = {
                .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                .codeSize = codes[i].size_bytes(),
                .pCode    = codes[i].data(),
            };
            ok &= vkCreateShaderModule(device.device, &module_info, nullptr, &modules[i]) == VK_SUCCESS;
        }
        const VkPipelineShaderStageCreateInfo stages[] = {
            { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT,   .module = modules[0], .pName = "main" },
            { .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = modules[1], .pName = "main" },
        };

        // Empty: vertices are read from buffers by the shader.
        const VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
        const VkPipelineInputAssemblyStateCreateInfo assembly = {
            .sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = to_vulkan(graphics->topology),
        };
        const VkPipelineViewportStateCreateInfo viewport = {
            .sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
            .viewportCount = 1, // the size is set when the pass begins
            .scissorCount  = 1,
        };
        const VkPipelineRasterizationStateCreateInfo rasterization = {
            .sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = VK_POLYGON_MODE_FILL,
            .cullMode    = static_cast<VkCullModeFlags>(graphics->cull == Cull::NONE ? VK_CULL_MODE_NONE
                         : graphics->cull == Cull::BACK ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_FRONT_BIT),
            .frontFace   = VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .lineWidth   = 1.0f,
        };
        const VkPipelineMultisampleStateCreateInfo multisample = {
            .sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        };
        const VkPipelineDepthStencilStateCreateInfo depth = {
            .sType            = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable  = graphics->depth_format.has_value(),
            .depthWriteEnable = graphics->depth_write,
            .depthCompareOp   = to_vulkan(graphics->depth_compare),
        };
        const std::vector<VkPipelineColorBlendAttachmentState> blends(graphics->color_formats.size(), to_vulkan(graphics->blend));
        const VkPipelineColorBlendStateCreateInfo blend = {
            .sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = static_cast<uint32_t>(blends.size()),
            .pAttachments    = blends.data(),
        };
        const VkDynamicState dynamic_states[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
        const VkPipelineDynamicStateCreateInfo dynamic = {
            .sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
            .dynamicStateCount = 2,
            .pDynamicStates    = dynamic_states,
        };

        std::vector<VkFormat> formats;
        for (const Format format : graphics->color_formats) formats.push_back(to_vulkan(format));
        const VkPipelineRenderingCreateInfo rendering = {
            .sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .colorAttachmentCount    = static_cast<uint32_t>(formats.size()),
            .pColorAttachmentFormats = formats.data(),
            .depthAttachmentFormat   = graphics->depth_format ? to_vulkan(*graphics->depth_format) : VK_FORMAT_UNDEFINED,
        };
        const VkGraphicsPipelineCreateInfo pipeline_info = {
            .sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .pNext               = &rendering,
            .stageCount          = 2,
            .pStages             = stages,
            .pVertexInputState   = &vertex_input,
            .pInputAssemblyState = &assembly,
            .pViewportState      = &viewport,
            .pRasterizationState = &rasterization,
            .pMultisampleState   = &multisample,
            .pDepthStencilState  = &depth,
            .pColorBlendState    = &blend,
            .pDynamicState       = &dynamic,
            .layout              = device.bindless.pipeline_layout, // the same as compute
        };
        ok = ok && vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline) == VK_SUCCESS;
        for (const VkShaderModule module : modules) vkDestroyShaderModule(device.device, module, nullptr);
        if (!ok) return std::unexpected(Error{Error::Code::PIPELINE_CREATION_FAILED});
        return {};
    }

}