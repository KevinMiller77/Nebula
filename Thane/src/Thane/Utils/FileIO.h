#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace Thane {
    bool LoadFile(const std::filesystem::path& path, std::string& contents);
    bool LoadFile(const std::filesystem::path& path, std::vector<uint8_t>& contents);

    bool IsPortableFileName(const std::string& name);

    std::vector<std::filesystem::path> ListVisibleFiles(const std::filesystem::path& folder);

    // Whatever goes wrong, the file holds either all of the old contents or all of the new
    bool SaveFile(const std::filesystem::path& path, const std::string& contents);
}
