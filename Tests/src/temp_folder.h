#pragma once

#include <filesystem>
#include <iterator>
#include <string>

#include <Utils/GUID.h>

// A new empty folder, deleted at the end of the test
class TempFolder {
public:
    TempFolder() : m_Path(std::filesystem::temp_directory_path() / ("thane-" + Thane::GUID::Generate().ToString())) {
        std::filesystem::create_directories(m_Path);
    }

    ~TempFolder() {
        std::error_code error;
        std::filesystem::remove_all(m_Path, error);
    }

    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;

    const std::filesystem::path& Path() const { return m_Path; }
    std::filesystem::path operator/(const std::string& name) const { return m_Path / std::filesystem::u8path(name); }

    size_t FileCount() const {
        std::filesystem::directory_iterator files(m_Path);
        return std::distance(begin(files), end(files));
    }

private:
    std::filesystem::path m_Path;
};
