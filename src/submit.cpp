#include "device_impl.hpp"


namespace swamp
{
    CommandSlot &DeviceImpl::acquire_command_slot()
    {
        if (!command_slots.empty() && Ticket{this, command_slots.front().ticket}.is_done())
        {
            command_slots.push_back(command_slots.front());
            command_slots.pop_front();
            check(vkResetCommandPool(device, command_slots.back().pool, 0), "vkResetCommandPool");
        } else
        {
            CommandSlot& slot = command_slots.emplace_back();

            const VkCommandPoolCreateInfo pool_info =
            {
                .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                .flags            = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                .queueFamilyIndex = main_queue.queue_family_index,
            };
            check(vkCreateCommandPool(device, &pool_info, nullptr, &slot.pool), "vkCreateCommandPool");

            const VkCommandBufferAllocateInfo cmd_info =
            {
                .sType              = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                .commandPool        = slot.pool,
                .level              = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                .commandBufferCount = 1,
            };
            check(vkAllocateCommandBuffers(device, &cmd_info, &slot.cmd), "vkAllocateCommandBuffers");
        }

        command_slots.back().presents.clear();
        command_slots.back().ticket = UINT64_MAX;
        return command_slots.back();
    }



    Ticket
    DeviceImpl::submit(const std::function<void(Commands&)>& record)
    {
        if (last_value >= kMaxPendingSubmits) {
            Ticket{this, last_value - kMaxPendingSubmits + 1}.wait();
        }

        CommandSlot& slot = acquire_command_slot();

        const VkCommandBufferBeginInfo begin_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        };

        check(vkBeginCommandBuffer(slot.cmd, &begin_info), "vkBeginCommandBuffer");

        Commands commands{*this, slot};
        record(commands);

        check(vkEndCommandBuffer(slot.cmd), "vkEndCommandBuffer");
        slot.ticket = ++last_value;

        const VkCommandBufferSubmitInfo cmd_info = {
            .sType         = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
            .commandBuffer = slot.cmd,
        };
        const auto semaphore_info = [](VkSemaphore semaphore, std::uint64_t value = 0) {
            return VkSemaphoreSubmitInfo{
                .sType     = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                .semaphore = semaphore,
                .value     = value, // only used by the timeline
                .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            };
        };

        std::vector<VkSemaphoreSubmitInfo> waits;
        std::vector<VkSemaphoreSubmitInfo> signals{ semaphore_info(timeline, slot.ticket) };

        for (const auto& [window, image] : slot.presents)
        {
            waits.push_back(semaphore_info(window->slots[window->current].acquired));
            signals.push_back(semaphore_info(window->render_finished[image]));
        }

        const VkSubmitInfo2 submit_info = {
            .sType                    = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
            .waitSemaphoreInfoCount   = static_cast<uint32_t>(waits.size()),
            .pWaitSemaphoreInfos      = waits.data(),
            .commandBufferInfoCount   = 1,
            .pCommandBufferInfos      = &cmd_info,
            .signalSemaphoreInfoCount = static_cast<uint32_t>(signals.size()),
            .pSignalSemaphoreInfos    = signals.data(),
        };
        check(vkQueueSubmit2(main_queue.queue, 1, &submit_info, VK_NULL_HANDLE), "vkQueueSubmit2");

        const Ticket ticket{this, slot.ticket};

        for (const auto& [window, image] : slot.presents)
        {
            const VkPresentInfoKHR present_info = {
                .sType              = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                .waitSemaphoreCount = 1,
                .pWaitSemaphores    = &window->render_finished[image],
                .swapchainCount     = 1,
                .pSwapchains        = &window->swapchain,
                .pImageIndices      = &image,
            };
            const VkResult result = vkQueuePresentKHR(main_queue.queue, &present_info);
            if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
                window->dirty = true;
            else
                check(result, "vkQueuePresentKHR");

            window->slots[window->current].ticket = ticket;
            window->current = (window->current + 1) % window->slots.size();
        }
        return ticket;
    }

    Ticket
    Device::submit(const std::function<void(Commands&)>& record)
    {
        return impl_->submit(record);
    }
}
