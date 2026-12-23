#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <unordered_map>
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

    private:
        void AddOriginal(const std::vector<AssetEntry>& sameID);

        void LoadIndex();
        void SaveIndex() const;

        std::unordered_map<GUID, AssetEntry> m_Entries;

        std::filesystem::path m_IndexFile;
        // The paths, by ID
        std::map<GUID, std::string> m_LastSeen;
    };
}
