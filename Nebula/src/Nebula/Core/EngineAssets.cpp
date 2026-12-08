#include "EngineAssets.h"

#include <filesystem>

#include <Core/PlatformInfo.h>
#include <Graphics/RendererAPI.h>
#include <Utils/Logging.h>

#if defined(NEB_PLATFORM_MACOS)
#include <mach-o/dyld.h>
#endif

namespace Nebula {
    static std::filesystem::path ExecutableDir() {
#if defined(NEB_PLATFORM_MACOS)
        char buffer[4096];
        uint32_t size = sizeof(buffer);
        if (_NSGetExecutablePath(buffer, &size) != 0)
            return {};

        return std::filesystem::weakly_canonical(buffer).parent_path();
#elif defined(NEB_PLATFORM_WINDOWS)
        char buffer[MAX_PATH];
        DWORD length = GetModuleFileNameA(nullptr, buffer, MAX_PATH);
        if (length == 0)
            return {};

        return std::filesystem::path(std::string(buffer, length)).parent_path();
#elif defined(NEB_PLATFORM_LINUX)
        std::error_code error;
        std::filesystem::path exe = std::filesystem::read_symlink("/proc/self/exe", error);
        return error ? std::filesystem::path() : exe.parent_path();
#else
        return {};
#endif
    }

    static std::string FindRoot() {
        std::filesystem::path exeDir = ExecutableDir();

        // Shipped builds carry the assets next to the executable, or in the .app's Resources
        std::filesystem::path candidates[] = {
            exeDir / "NebulaAssets",
            exeDir / ".." / "Resources" / "NebulaAssets",
            NEB_ENGINE_ASSET_DIR,
        };

        for (const std::filesystem::path& candidate : candidates) {
            std::error_code error;
            if (!candidate.empty() && std::filesystem::is_directory(candidate, error))
                return std::filesystem::weakly_canonical(candidate).string();
        }

        LOG_ERR("[EngineAssets] Could not find the engine assets. Looked next to the executable and in %s\n", NEB_ENGINE_ASSET_DIR);
        return NEB_ENGINE_ASSET_DIR;
    }

    const std::string& EngineAssets::Root() {
        static std::string root = FindRoot();
        return root;
    }

    std::string EngineAssets::Path(const std::string& relative) {
        return (std::filesystem::path(Root()) / relative).string();
    }

    std::string EngineAssets::ShaderPath(const std::string& name) {
        switch (RendererAPI::GetAPI()) {
            case RendererAPI::API::Metal:   return Path(name + ".metal");
            case RendererAPI::API::OpenGL:  return Path(name + ".glsl");
            default:                        return Path(name);
        }
    }
}
