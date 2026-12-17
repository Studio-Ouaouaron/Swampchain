#pragma once
#include <cstdint>

#include "Error.hpp"
#include "Resource.h"
#include "Resource.h"


namespace swamp
{
    struct ImageData;

    enum class Format {
        // Image2D<float> / Image3D<float>
        RGBA8, RGBA16F, RGBA32F, RG16F, R8, R16F, R32F,
        // Image2D<uint32_t> / Image3D<uint32_t>
        R8U, R16U, R32U, RG16U, RGBA8U,
        // Depth targets of graphics passes
        D32F,
    };

    class Image : public Resource<ImageData>
    {
    public:
        struct CreateInfo {
            uint32_t width  = 0;
            uint32_t height = 0;
            uint32_t depth  = 1;
            Format format   = Format::RGBA8;
        };
        enum class ErrorCode {
            UNKNOWN,
            OUT_OF_POOL_MEMORY,
            INVALID_SIZE,
            IMAGE_CREATION_FAILED,
        };
        using Error = swamp::Error<ErrorCode>;

        [[nodiscard]] uint32_t index() const noexcept { return handle_.index; } ///< index in global descriptor bindless array.
        [[nodiscard]] uint32_t index_for(bool is_uint, bool is_3d) const;
    private:
        friend class Device;
        friend class Commands;
        Image(DeviceImpl* device, Handle<ImageData> handle) : Resource(device, handle) {}
    };

}
