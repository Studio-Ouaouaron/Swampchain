#include <swampchain/swampchain.h>

#include <chrono>
#include <print>
#include <vector>
#include <cmath>

#include "voxels.h"

constexpr int kVoxels = WORLD_SIZE * BRICK_SIZE; // 128

/// The color of a voxel, or 0 if it's empty.
uint32_t sphere(int x, int y, int z)
{
    const float dx = x + 0.5f - kVoxels / 2, dy = y + 0.5f - kVoxels / 2, dz = z + 0.5f - kVoxels / 2;
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (distance > 60) return 0;

    // Light from above, plus a little randomness so that each voxel stands out.
    const uint32_t random = (x * 73856093u ^ y * 19349663u ^ z * 83492791u) * 2654435761u >> 24; // 0 to 255
    const float    light  = 0.6f + 0.3f * dy / distance + 0.1f * random / 255;
    const auto  channel = [&](int position) { return static_cast<uint32_t>((55 + position * 200 / kVoxels) * light); };
    return channel(x) | channel(y) << 8 | channel(z) << 16 | 255u << 24;
}

int main()
{
    auto device = swamp::Device::create({
        .enable_validation = true,
        .message_handler = [](swamp::Severity, std::string_view msg) { std::println("[SWAMPCHAIN]: {}", msg); },
    }).value();

    // Build the bricks, keeping only those that aren't empty.
    std::vector<uint32_t> brick_map, voxels;
    for (int bz = 0; bz < WORLD_SIZE; ++bz)
    for (int by = 0; by < WORLD_SIZE; ++by)
    for (int bx = 0; bx < WORLD_SIZE; ++bx)
    {
        std::vector<uint32_t> brick;
        bool empty = true;
        for (int z = 0; z < BRICK_SIZE; ++z)
        for (int y = 0; y < BRICK_SIZE; ++y)
        for (int x = 0; x < BRICK_SIZE; ++x)
        {
            brick.push_back(sphere(bx * BRICK_SIZE + x, by * BRICK_SIZE + y, bz * BRICK_SIZE + z));
            if (brick.back() != 0) empty = false;
        }
        if (!empty) voxels.insert(voxels.end(), brick.begin(), brick.end());
        brick_map.push_back(empty ? 0 : voxels.size() / brick.size()); // its number + 1
    }
    std::println("{} bricks out of {}", voxels.size() / 64, brick_map.size());

    auto brick_map_buffer = device.create_buffer<uint32_t>(brick_map.size()).value();
    auto voxel_buffer     = device.create_buffer<uint32_t>(voxels.size()).value();
    device.write(brick_map_buffer, brick_map);
    device.write(voxel_buffer, voxels);

    auto window   = device.create_window({ .title = "Voxels" }).value();
    auto image    = device.create_image({ .width = 1280, .height = 720 }).value();
    auto pipeline = device.create_compute_pipeline({ .file = EXAMPLE_DIR "/voxels.slang" }).value();

    const auto start = std::chrono::steady_clock::now();
    bool running = true;
    while (running)
    {
        while (auto event = swamp::poll_event())
            if (std::holds_alternative<swamp::QuitEvent>(*event))
                running = false;

        device.reload_shaders();
        const float time = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();

        device.submit([&](swamp::Commands& cmd) {
            cmd.compute("voxels", [&](swamp::ComputePass& pass) {
                pass.bind(pipeline);
                pass.push(VoxelPush{
                    .image     = image,
                    .angle     = time * 0.5f,
                    .brick_map = brick_map_buffer,
                    .voxels    = voxel_buffer,
                });
                pass.dispatch(1280, 720);
            });
            cmd.present(window, image);
        });
    }

    device.destroy_pipeline(pipeline);
    device.destroy_image(image);
    device.destroy_window(window);
    device.destroy_buffer(brick_map_buffer);
    device.destroy_buffer(voxel_buffer);
}