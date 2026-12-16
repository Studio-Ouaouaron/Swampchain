#include <swampchain/swampchain.h>
#include <print>

#include "gradient.h"
#include "swampchain/slang.h"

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
        .title = "Compute example"
    }).value();

    swamp::Image image = device->create_image({
        .width = 1280,
        .height = 720,
    }).value();

    auto pipeline      = device->create_compute_pipeline({ .file = EXAMPLE_DIR "/gradient.slang" }).value();
    auto band_pipeline = device->create_compute_pipeline({ .file = EXAMPLE_DIR "/band.slang" }).value();

    const auto start = std::chrono::steady_clock::now();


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
        const float time = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();

        device->submit([&](swamp::Commands& cmd) {
            cmd.compute("gradient", [&](swamp::ComputePass& pass) {
                pass.bind(pipeline);
                pass.push(GradientPush{ .image = image.index(), .time = time });
                pass.dispatch(1280, 720);
            });
            cmd.compute("band", [&](swamp::ComputePass& pass) {
                pass.bind(band_pipeline);
                pass.push(GradientPush{ .image = image.index(), .time = time });
                pass.dispatch(1280, 720);
            });
            cmd.present(window, image);
        });
        device->reload_shaders();
    }

    device->destroy_pipeline(pipeline);
    device->destroy_pipeline(band_pipeline);
    device->destroy_window(window);
    device->destroy_image(image);
}
