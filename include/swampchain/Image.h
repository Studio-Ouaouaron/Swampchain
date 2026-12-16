#pragma once
#include <cstdint>

#include "Error.hpp"
#include "Resource.h"
#include "Resource.h"


namespace swamp
{
    struct ImageData;

    enum class Format { RGBA8, RGBA16F };

    class Image : public Resource<ImageData>
    {
    public:
        struct CreateInfo {
            uint32_t width  = 0;
            uint32_t height = 0;
            Format format = Format::RGBA8;
        };
        enum class ErrorCode {
            UNKNOWN,
            OUT_OF_POOL_MEMORY,
            INVALID_SIZE,
            IMAGE_CREATION_FAILED,
        };
        using Error = swamp::Error<ErrorCode>;

        [[nodiscard]] uint32_t index() const noexcept { return handle_.index; } ///< index in global descriptor bindless array.

    private:
        friend class Device;
        friend class Commands;
        Image(DeviceImpl* device, Handle<ImageData> handle) : Resource(device, handle) {}
    };

}
