#pragma once

#include <filesystem>
#include <string>

namespace Thane {
    bool LoadFile(const std::filesystem::path& path, std::string& contents);

    // Whatever goes wrong, the file holds either all of the old contents or all of the new
    bool SaveFile(const std::filesystem::path& path, const std::string& contents);
}
