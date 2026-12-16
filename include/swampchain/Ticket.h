#pragma once
#include <cstdint>


namespace swamp
{
    struct DeviceImpl;

    class Ticket
    {
    public:
        Ticket() = default;

        [[nodiscard]] bool is_done() const;
        void wait() const;
    private:
        friend struct DeviceImpl;
        friend struct ShaderErrors;
        Ticket(DeviceImpl* device, std::uint64_t value) : device_(device), value_(value) {}

        DeviceImpl* device_{nullptr};
        uint64_t value_{0};
    };
}