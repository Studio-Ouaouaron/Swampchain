#include "swampchain/slang.h"

#include <cstring>
#include <fstream>
#include <iterator>
#include <slang-com-ptr.h>
#include <slang.h>

namespace swamp {
    using Slang::ComPtr;

    std::expected<CompiledShader, std::string>
    compile_slang(const std::filesystem::path& file, const std::string& entry_point)
    {
        // Slow to create (a few hundred ms), so it's kept for the whole program.
        static const ComPtr<slang::IGlobalSession> global = [] {
            ComPtr<slang::IGlobalSession> session;
            slang::createGlobalSession(session.writeRef());
            return session;
        }();
        if (!global) return std::unexpected("Slang could not start");

        std::ifstream stream(file);
        if (!stream) return std::unexpected("Cannot open " + file.string());
        const std::string source{std::istreambuf_iterator<char>(stream), {}};

        // A new session each time, because a session remembers the files it already read.
        slang::TargetDesc target;
        target.format  = SLANG_SPIRV;
        target.profile = global->findProfile("spirv_1_6");
        target.forceGLSLScalarBufferLayout = true; // same memory layout as C++ structs

        const std::string folder = file.parent_path().string();
        const char* search_paths[] = { folder.c_str(), SWAMPCHAIN_INCLUDE_DIR };

        slang::SessionDesc desc;
        desc.targets         = &target;
        desc.targetCount     = 1;
        desc.searchPaths     = search_paths;
        desc.searchPathCount = 2;

        ComPtr<slang::ISession> session;
        if (SLANG_FAILED(global->createSession(desc, session.writeRef())))
            return std::unexpected("Slang could not create a session");

        ComPtr<slang::IBlob> log;
        const auto failure = [&] {
            return std::unexpected(log ? std::string(static_cast<const char*>(log->getBufferPointer()), log->getBufferSize())
                                       : std::string("Unknown Slang error"));
        };

        // Source -> module -> entry point -> linked program -> SPIR-V
        slang::IModule* module = session->loadModuleFromSourceString(
            file.stem().string().c_str(), file.string().c_str(), source.c_str(), log.writeRef());
        if (!module) return failure();

        ComPtr<slang::IEntryPoint> entry;
        if (SLANG_FAILED(module->findEntryPointByName(entry_point.c_str(), entry.writeRef())))
            return std::unexpected("No entry point named " + entry_point + " in " + file.string());

        slang::IComponentType* parts[] = { module, entry };
        ComPtr<slang::IComponentType> program;
        if (SLANG_FAILED(session->createCompositeComponentType(parts, 2, program.writeRef(), log.writeRef()))) return failure();

        ComPtr<slang::IComponentType> linked;
        if (SLANG_FAILED(program->link(linked.writeRef(), log.writeRef()))) return failure();

        ComPtr<slang::IBlob> code;
        if (SLANG_FAILED(linked->getEntryPointCode(0, 0, code.writeRef(), log.writeRef()))) return failure();

        CompiledShader result;
        result.spirv.resize(code->getBufferSize() / sizeof(uint32_t));
        std::memcpy(result.spirv.data(), code->getBufferPointer(), code->getBufferSize());

        for (SlangInt32 i = 0; i < module->getDependencyFileCount(); ++i)
            result.files.emplace_back(module->getDependencyFilePath(i));
        return result;
    }
}