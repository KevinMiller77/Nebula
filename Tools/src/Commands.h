#pragma once

#include <filesystem>

namespace Thane {
    namespace Commands {
        bool Import(const std::filesystem::path& source, const std::filesystem::path& to);
        bool Reimport(const std::filesystem::path& asset, const std::filesystem::path& source);
        bool Copy(const std::filesystem::path& asset, const std::filesystem::path& to);
        bool Check(const std::filesystem::path& project);
    }
}
