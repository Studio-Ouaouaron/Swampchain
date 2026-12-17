#pragma once
#include "Handle.h"


namespace swamp {
    struct DeviceImpl;

    /// Class for manually managed resources using generational handles.
    template <class Data>
    class Resource
    {
    public:
        /// @brief true if the handle for the resource is valid false if it isn't.
        [[nodiscard]] bool valid() const noexcept;
        bool operator==(const Resource&) const = default;
    protected:
        [[nodiscard]] Handle<Data> handle() const noexcept { return handle_; }

        Resource(DeviceImpl* device, Handle<Data> handle) : device_(device), handle_(handle) {}

        /// @brief returns a reference to the underlying data in the generationnal pool in the device.
        [[nodiscard]] Data& data() const;

        DeviceImpl*  device_;
        Handle<Data> handle_;
    };
}
