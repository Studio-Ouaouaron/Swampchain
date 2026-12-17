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
    });
    if (!device)
    {
        std::println(stderr, "Device creation failed (error {})", static_cast<int>(device.error().code()));
        return 1;
    }

    auto window   = device->create_window({ .title = "Triangle" }).value();
    auto image    = device->create_image({ .width = 1280, .height = 720 }).value();
    auto pipeline = device->create_graphics_pipeline({ .file = EXAMPLE_DIR "/triangle.slang" }).value();

    bool running = true;
    while (running)
    {
        while (auto event = swamp::poll_event())
            if (std::holds_alternative<swamp::QuitEvent>(*event))
                running = false;

        device->reload_shaders();

        device->submit([&](swamp::Commands& cmd) {
            cmd.graphics("triangle", { .colors = {{ image, swamp::Color{ 0.05f, 0.06f, 0.1f, 1 } }} },
                [&](swamp::GraphicsPass& pass) {
                    pass.bind(pipeline);
                    pass.draw(3);
                });
            cmd.present(window, image);
        });
    }

    device->destroy_window(window);
    device->destroy_image(image);
    device->destroy_pipeline(pipeline);

    return 0;
}
