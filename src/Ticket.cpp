#include "swampchain/Ticket.h"
#include "device_impl.hpp"

namespace swamp
{
    bool
    Ticket::is_done() const
    {
        if (!device_) return true;

        uint64_t current = 0;
        device_->check(vkGetSemaphoreCounterValue(device_->device, device_->timeline, &current),
            "vkGetSemaphoreCounterValue");
        return current >= value_;
    }

    void
    Ticket::wait() const
    {
        if (!device_) return;

        const VkSemaphoreWaitInfo info ={
            .sType          = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO,
            .semaphoreCount = 1,
            .pSemaphores    = &device_->timeline,
            .pValues        = &value_,
        };
        device_->check(vkWaitSemaphores(device_->device, &info, UINT64_MAX), "vkWaitSemaphores");
    }
}
