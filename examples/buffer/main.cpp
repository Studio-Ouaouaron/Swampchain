#include <swampchain/swampchain.h>
#include <print>

#include "double.h"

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

    auto buffer   = device->create_buffer<float>(4).value();
    auto pipeline = device->create_compute_pipeline({ .file = EXAMPLE_DIR "/double.slang" }).value();

    device->write(buffer, std::vector<float>{ 1, 2, 3, 4 });

    device->submit([&](swamp::Commands& cmd) {
        cmd.compute("double", [&](swamp::ComputePass& pass) {
            pass.bind(pipeline);
            pass.push(DoublePush{ .values = buffer, .count = 4 });
            pass.dispatch(4);
        });
    });

    /// Read blocks, to have a non blocking readback, use cmd.read() inside submit instead and try_get() or is_ready() on the output.
    /// Get can be used on readback to wait for the gpu ticket to finish.
    for (float value : device->read(buffer))
        std::println("{}", value); // 2 4 6 8

    device->destroy_pipeline(pipeline);
    device->destroy_buffer(buffer);
}
