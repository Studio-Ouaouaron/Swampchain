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

    void ShaderErrors::remove(DeviceImpl& device, uint32_t id)
    {
        if (id == 0) return;
        report(device, id); // last chance
        shaders[id].name.clear();
    }

    void ShaderErrors::report(DeviceImpl& device, uint32_t id)
    {
        const Entry entry = reinterpret_cast<const Entry*>(buffer.mapped)[id];
        if (entry.found == 0 || shaders[id].reported) return;

        shaders[id].reported = true;
        device.report(Severity::Error, std::format("{}: {} index {}, outside of a Span of {} elements",
            shaders[id].name, entry.is_write ? "writes" : "reads", entry.index, entry.count));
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

            if (shader.ready_at == 0) shader.ready_at = device.last_value;
            if (!Ticket{&device, shader.ready_at}.is_done()) continue;

            report(device, id);
        }
    }
}