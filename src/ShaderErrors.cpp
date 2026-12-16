#include "ShaderErrors.hpp"

#include <cstring>
#include <format>

#include "device_impl.hpp"

namespace swamp {
    void ShaderErrors::init(DeviceImpl& device, uint32_t max_shaders)
    {
        shaders.resize(max_shaders + 1); // 0 isn't used
        const uint64_t size = shaders.size() * sizeof(Entry);
        device.require(buffer.init(device, { .size = size, .memory = Memory::READBACK }).has_value(),
                       "Out of memory for shader errors");
        std::memset(buffer.mapped, 0, size);
        device.bindless.set_error_buffer(device.device, buffer.buffer);
    }

    void ShaderErrors::deinit(DeviceImpl& device) { buffer.destroy(device); }

    uint32_t ShaderErrors::add(const std::string& name)
    {
        for (uint32_t id = 1; id < shaders.size(); ++id)
        {
            if (!shaders[id].name.empty()) continue;
            shaders[id].name = name;
            reset(id);
            return id;
        }
        return 0; // full: this shader isn't checked
    }

    void ShaderErrors::remove(uint32_t id)
    {
        if (id != 0) shaders[id].name.clear();
    }

    void ShaderErrors::reset(uint32_t id)
    {
        if (id == 0) return;
        reinterpret_cast<Entry*>(buffer.mapped)[id] = {};
        shaders[id].ready_at = 0;
        shaders[id].reported = false;
    }

    void ShaderErrors::check(DeviceImpl& device)
    {
        const auto* entries = reinterpret_cast<const volatile Entry*>(buffer.mapped);
        for (uint32_t id = 1; id < shaders.size(); ++id)
        {
            Shader& shader = shaders[id];
            if (shader.name.empty() || shader.reported || entries[id].found == 0) continue;

            // The GPU may still be writing the details: wait until everything sent so far is done.
            if (shader.ready_at == 0) shader.ready_at = device.last_value;
            if (!Ticket{&device, shader.ready_at}.is_done()) continue;

            shader.reported = true;
            device.report(Severity::Error, std::format("{}: {} index {}, outside of a Span of {} elements",
                shader.name, entries[id].is_write ? "writes" : "reads", +entries[id].index, +entries[id].count));
        }
    }
}