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
        if (info.file.empty()) return create(device, info.spirv);
        if (device.debug) debug_id = device.shader_errors.add(info.file.filename().string());
        const auto shader = compile_slang(info.file, info.entry_point, debug_id);

        if (!shader)
        {
            device.report(Severity::Error, shader.error());
            return std::unexpected(Error{Error::Code::COMPILATION_FAILED});
        }
        file        = info.file;
        entry_point = info.entry_point;
        watched     = watch(shader->files);
        return create(device, shader->spirv);
    }

    std::expected<void, PipelineError> PipelineData::create(DeviceImpl& device, std::span<const uint32_t> spirv)    {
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
        const uint32_t new_id = device.debug ? device.shader_errors.add(file.filename().string()) : 0;

        const auto shader = compile_slang(file, entry_point, new_id);
        if (!shader)
        {
            device.shader_errors.remove(device, new_id);
            device.report(Severity::Error, shader.error());
            return;
        }

        PipelineData fresh;
        if (!fresh.create(device, shader->spirv))
        {
            device.shader_errors.remove(device, new_id);
            device.report(Severity::Error, "Could not recreate the pipeline of " + file.string());
            return;
        }

        device.when_unused([&device, old_pipeline = pipeline, old_id = debug_id] {
            device.shader_errors.remove(device, old_id);
            vkDestroyPipeline(device.device, old_pipeline, nullptr);
        });
        pipeline   = fresh.pipeline;
        group_size = fresh.group_size;
        debug_id   = new_id;
        watched    = watch(shader->files);
        device.report(Severity::Info, "Reloaded " + file.string());
    }
}