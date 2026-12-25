#pragma once

#include <filesystem>
#include <string>

namespace Thane {
    namespace Commands {
        bool New(const std::string& name);
        bool Import(const std::filesystem::path& source, const std::filesystem::path& to);
        bool Reimport(const std::filesystem::path& asset, const std::filesystem::path& source);
        bool Copy(const std::filesystem::path& asset, const std::filesystem::path& to);
        bool Check(const std::filesystem::path& project);
        bool TestInput(const std::filesystem::path& logFolder);
    }
}
