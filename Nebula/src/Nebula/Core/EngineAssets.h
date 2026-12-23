#pragma once
#include <string>

namespace Nebula {
    // Built-in engine assets (shaders, fonts), found without relying on the working directory.
    class EngineAssets {
    public:
        static const std::string& Root();
        static std::string Path(const std::string& relative);

        static std::string ShaderFilePath(const std::string& name);
    };
}
