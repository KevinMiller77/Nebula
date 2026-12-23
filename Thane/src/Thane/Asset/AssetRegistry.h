#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <Asset/AssetFile.h>
#include <Utils/GUID.h>

namespace Thane {
    struct AssetEntry {
        AssetHeader Header;
        std::string Path;
    };

    struct FileStamp {
        uint64_t Size = 0;
        int64_t Modified = 0;
        std::string Path;

        bool operator==(const FileStamp& other) const { return Size == other.Size && Modified == other.Modified && Path == other.Path; }
    };

    class AssetRegistry {
    public:
        void Scan(const std::filesystem::path& folder, const std::filesystem::path& indexFile);
        void Add(const AssetEntry& entry);

        void SaveIndex() const;

        std::vector<AssetEntry> GetAll() const;
        const AssetEntry* Find(const GUID& id) const;
        const AssetEntry* Find(const std::string& type, const std::string& codeName) const;

        std::string ClosestCodeName(const std::string& type, const std::string& codeName) const;

        FileStamp GetSourceStamp(const GUID& id) const;
        void SetSourceStamp(const GUID& id, const FileStamp& source);

    private:
        struct LastSeen {
            std::string Path;
            std::string CodeName;
            FileStamp Source;
        };

        void AddOriginal(const std::vector<AssetEntry>& sameID);
        void ClaimCodeName(const AssetEntry& entry);

        void LoadIndex();

        std::unordered_map<GUID, AssetEntry> m_Entries;
        std::map<std::pair<std::string, std::string>, GUID> m_IDByTypeAndCodeName;

        std::filesystem::path m_IndexFile;
        std::map<GUID, LastSeen> m_LastSeen;
    };
}
