#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    struct AssetHeader {
        std::string Type;
        uint32_t TypeVersion = 0;

        GUID ID;
        std::string CodeName;
    };

    class AssetFile {
    public:
        static constexpr uint32_t FormatVersion = 1;

        static bool HasExtension(const std::filesystem::path& path);

        static bool Save(Asset& asset, const std::filesystem::path& path);
        static Ref<Asset> Load(const std::filesystem::path& path);
        template<typename T>
        static Ref<T> Load(const std::filesystem::path& path) { return std::dynamic_pointer_cast<T>(Load(path)); }

        static std::optional<AssetHeader> ReadHeader(const std::filesystem::path& path);
        static bool ReadData(const std::filesystem::path& path, YAML::Node& data);

        static bool Copy(const std::filesystem::path& from, const std::filesystem::path& to, const std::string& codeName);
    };
}
