#pragma once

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
        // Relative to the asset folder, with forward slashes
        std::string Path;
    };

    // Knows where every asset file is, so files can be moved and renamed freely.
    // The index file remembers where this computer last saw each one, to tell an original from its copy
    class AssetRegistry {
    public:
        void Scan(const std::filesystem::path& folder, const std::filesystem::path& indexFile);
        // Adds a file saved after the scan, or updates it
        void Add(const AssetEntry& entry);

        // Null if there is none
        const AssetEntry* Find(const GUID& id) const;
        const AssetEntry* Find(const std::string& type, const std::string& codeName) const;

        // For error messages. Empty if no asset of the type has a code name
        std::string ClosestCodeName(const std::string& type, const std::string& codeName) const;

    private:
        struct LastSeen {
            std::string Path;
            std::string CodeName;
        };

        void AddOriginal(const std::vector<AssetEntry>& sameID);
        void ClaimCodeName(const AssetEntry& entry);

        void LoadIndex();
        void SaveIndex() const;

        std::unordered_map<GUID, AssetEntry> m_Entries;
        // By type, then code name
        std::map<std::pair<std::string, std::string>, GUID> m_CodeNames;

        std::filesystem::path m_IndexFile;
        std::map<GUID, LastSeen> m_LastSeen;
    };
}
