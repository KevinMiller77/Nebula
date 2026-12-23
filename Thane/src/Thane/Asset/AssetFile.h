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

    // Reads and writes thebbles, text or binary. Every failure is logged with the file's name
    class AssetFile {
    public:
        static constexpr uint32_t FormatVersion = 1;
        static constexpr char Extension[] = ".thebble";

        static bool Save(Asset& asset, const std::filesystem::path& path);
        static Ref<Asset> Load(const std::filesystem::path& path);
        // Null if the file holds another type
        template<typename T>
        static Ref<T> Load(const std::filesystem::path& path) { return std::dynamic_pointer_cast<T>(Load(path)); }

        // Stops before the asset's data
        static std::optional<AssetHeader> ReadHeader(const std::filesystem::path& path);
    };
}
