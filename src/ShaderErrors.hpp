#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "Buffer_impl.hpp"

namespace swamp {
    /// Collects the mistakes found by Span in shaders. Only used in debug.
    struct ShaderErrors
    {
        void init(DeviceImpl& device, uint32_t max_shaders);
        void deinit(DeviceImpl& device);

        uint32_t add(const std::string& name); ///< Returns the shader's id, or 0 if there's no room.
        void remove(DeviceImpl& device, uint32_t id);
        void report(DeviceImpl& device, uint32_t id);
        void reset(uint32_t id);               ///< The shader can report again. The GPU must be done with it.
        void check(DeviceImpl& device);        ///< Reports new errors.

        struct Entry { uint32_t found, index, count, is_write; };

        struct Shader
        {
            std::string   name;
            std::uint64_t ready_at = 0;
            bool          reported = false;
        };
        BufferData          buffer;
        std::vector<Shader> shaders;
    };
}