#include <swampchain/swampchain.h>
#include <print>

int main()
{
    auto device = swamp::Device::create(
{
        .enable_validation = true,
        .message_handler = [](swamp::Severity, std::string_view msg)
        {
            std::println("[VALIDATION]: {}", msg);
        },
        .window_cap = 1
    });
    if (!device)
    {
        std::println(stderr, "Device creation failed (error {})", static_cast<int>(device.error().code()));
        return 1;
    }

    /// Will crash the program if window creation failed because of value() without checking.
    swamp::Window window = device->create_window({}).value();

    bool running = true;
    while (running)
    {
        while (auto event = swamp::poll_event())
        {
            if (std::holds_alternative<swamp::QuitEvent>(event.value()))
            {
                running = false;
            }
        }
    }

    device->destroy_window(window);
}
