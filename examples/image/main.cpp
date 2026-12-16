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

    swamp::Window window = device->create_window({
        .title = "Image example"
    }).value();

    swamp::Image image = device->create_image({
        .width = 1280,
        .height = 720,
    }).value();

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
        device->submit([&](swamp::Commands& cmd) {
            cmd.clear(image, { 1.0f, 0.5f, 0.0f, 1.0f });
            cmd.present(window, image);
        });
    }

    /// Forgetting to destroy elements before the device is deleted will print errors using the message handler if it isnt set to nullptr.
    device->destroy_window(window);
    device->destroy_image(image);
}
