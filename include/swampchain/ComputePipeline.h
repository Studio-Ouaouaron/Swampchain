#pragma once
#include <cstdint>
#include <span>
#include <filesystem>

#include "Error.hpp"
#include "Resource.h"

namespace swamp {
    struct PipelineData;

    /// outside the class as its shared between pipeline types
    enum class PipelineErrorCode {
        UNKNOWN,
        OUT_OF_POOL_MEMORY,
        INVALID_SPIRV,
        PIPELINE_CREATION_FAILED,
        COMPILATION_FAILED,
        NO_TARGET
    };
    using PipelineError = Error<PipelineErrorCode>;

    class ComputePipeline : public Resource<PipelineData>
    {
    public:
        struct CreateInfo
        {
            std::filesystem::path     file;
            std::string               entry_point = "main";
            std::span<const uint32_t> spirv = {}; ///< Only needed during creation.
        };
        using Error = PipelineError;

    private:
        friend class Device;
        friend class ComputePass;
        ComputePipeline(DeviceImpl* device, Handle<PipelineData> handle) : Resource(device, handle) {}
    };
}