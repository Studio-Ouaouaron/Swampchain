#pragma once

#include <string>
#include "Error.hpp"
#include "Handle.h"
#include "Resource.h"


namespace swamp {
    struct DeviceImpl;
    struct WindowData;

    class Window : public Resource<WindowData>
    {
    public:
        struct CreateInfo
        {
            std::string title = "swamp";
            int width = 1280;
            int height = 720;
        };
        enum class ErrorCode
        {
            UNKNOWN,
            OUT_OF_POOL_MEMORY,
            SURFACE_CREATION_FAILED,
            WINDOW_CREATION_FAILED,
        };
        using Error = swamp::Error<ErrorCode>;
        void capture_mouse(bool captured);
    private:
        friend class Device;
        friend class Commands;
        Window(DeviceImpl* device, Handle<WindowData> handle) : Resource(device, handle) {}
    };
}
