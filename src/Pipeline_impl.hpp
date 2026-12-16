#pragma once
#include <expected>
#include <string_view>
#include <volk.h>
#include <vector>

#include "swampchain/ComputePipeline.h"
#include "swampchain/GraphicsPipeline.h"

namespace swamp {
    struct PipelineData
    {
        using Error = PipelineError;
        static constexpr std::string_view kName = "Pipeline";

        std::expected<void, Error> init(DeviceImpl& device, const ComputePipeline::CreateInfo& info);

        std::expected<void, Error> init(DeviceImpl& device, const GraphicsPipeline::CreateInfo& info);
        void deinit(DeviceImpl& device);

        std::expected<void, Error> build(DeviceImpl& device);
        std::expected<void, Error> create_compute(DeviceImpl& device, std::span<const uint32_t> spirv);
        std::expected<void, Error> create_graphics(DeviceImpl& device, std::span<const uint32_t> vertex, std::span<const uint32_t> fragment);


        bool files_changed();
        void reload(DeviceImpl& device);

        VkPipeline pipeline = VK_NULL_HANDLE;
        VkExtent3D group_size{}; ///< From [numthreads(x, y, z)].

        struct WatchedFile { std::filesystem::path path; std::filesystem::file_time_type time; };
        std::filesystem::path    file;
        std::string              entry_point;
        std::optional<GraphicsPipeline::CreateInfo> graphics;
        std::vector<WatchedFile> watched;

        uint32_t debug_id = 0;
    };
}
