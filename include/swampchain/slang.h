#pragma once
#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace swamp {
    struct CompiledShader
    {
        std::vector<uint32_t>              spirv;
        std::vector<std::filesystem::path> files;
    };

    std::expected<CompiledShader, std::string>
    compile_slang(const std::filesystem::path& file, const std::string& entry_point = "main", uint32_t debug_id = 0);
}