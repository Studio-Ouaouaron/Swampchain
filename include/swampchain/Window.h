#pragma once
#include "Handle.h"


namespace swamp {
    struct WindowData;

    class Window
    {
    struct CreateInfo {

    };



    private:
        friend class Device;
        explicit Window(const Handle<WindowData> data) : handle(data) {}
        Handle<WindowData> handle;
    };
}
