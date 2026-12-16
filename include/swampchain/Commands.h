#pragma once
#include <functional>
#include <string_view>

#include "Color.h"
#include "ComputePass.h"
#include "Image.h"

namespace swamp
{
    struct DeviceImpl;
    class Device;
    struct CommandSlot;
    class Window;

    /// Records GPU work. Only valid inside the function given to Device::submit().
    class Commands
    {
    public:
        Commands(const Commands&) = delete;
        Commands& operator=(const Commands&) = delete;

        void compute(std::string_view name, const std::function<void(ComputePass&)>& record);


        void clear(const Image& image, const Color& color);

        void present(const Window& window, const Image& image);
    private:
        friend struct DeviceImpl;
        friend class Device;
        friend class ComputePass;
        Commands(DeviceImpl& device, CommandSlot& slot) : device_(device), slot_(slot) {}

        void barrier();
        void prepare(ImageData& data);

        DeviceImpl&  device_;
        CommandSlot& slot_;
    };
}
