#pragma once
#include "Handle.h"


namespace swamp {
    struct DeviceImpl;

    template <class Data>
    class Resource
    {
    public:
        [[nodiscard]] bool valid() const noexcept;

    protected:
        [[nodiscard]] Handle<Data> handle() const noexcept { return handle_; }

        Resource(DeviceImpl* device, Handle<Data> handle) : device_(device), handle_(handle) {}
        [[nodiscard]] Data& data() const;

        DeviceImpl*  device_;
        Handle<Data> handle_;
    };
}
