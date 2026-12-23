#pragma once

#include <filesystem>
#include <string>

namespace Thane {
    namespace NewGame {
        std::string TargetName(const std::string& name);

        bool WriteFiles(const std::filesystem::path& folder, const std::string& name);
        bool DownloadEngine(const std::filesystem::path& folder);
    }
}
