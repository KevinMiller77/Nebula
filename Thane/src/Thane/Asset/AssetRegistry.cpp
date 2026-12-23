#include "AssetRegistry.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace AssetIndexKeys {
        constexpr char ID[]   = "Id";
        constexpr char Path[] = "Path";
    }

    static bool IsHidden(const std::filesystem::path& path) {
        return path.filename().u8string()[0] == '.';
    }

    // Sorted by path, so every computer sees them in the same order
    static std::vector<AssetEntry> ReadHeaders(const std::filesystem::path& folder) {
        std::vector<AssetEntry> entries;

        std::error_code error;
        std::filesystem::recursive_directory_iterator file(folder, error), end;
        for (; !error && file != end; file.increment(error)) {
            if (IsHidden(file->path())) {
                file.disable_recursion_pending();
                continue;
            }

            if (file->path().extension() != AssetFile::Extension || file->is_symlink(error) || !file->is_regular_file(error))
                continue;

            if (std::optional<AssetHeader> header = AssetFile::ReadHeader(file->path()))
                entries.push_back({ *header, file->path().lexically_relative(folder).generic_u8string() });
        }

        if (error)
            LOG_ERR("[Asset] Couldn't read all of %s: %s\n", folder.u8string().c_str(), error.message().c_str());

        std::sort(entries.begin(), entries.end(), [](const AssetEntry& a, const AssetEntry& b) { return a.Path < b.Path; });

        return entries;
    }

    void AssetRegistry::Scan(const std::filesystem::path& folder, const std::filesystem::path& indexFile) {
        m_Entries.clear();

        m_IndexFile = indexFile;
        LoadIndex();

        std::vector<AssetEntry> files = ReadHeaders(folder);

        std::map<GUID, std::vector<AssetEntry>> filesByID;
        for (const AssetEntry& file : files)
            filesByID[file.Header.ID].push_back(file);

        for (const auto& [id, sameID] : filesByID)
            AddOriginal(sameID);

        SaveIndex();
    }

    void AssetRegistry::AddOriginal(const std::vector<AssetEntry>& sameID) {
        const GUID& id = sameID[0].Header.ID;
        std::string& lastSeen = m_LastSeen[id];

        auto original = sameID.begin();
        if (sameID.size() > 1) {
            original = std::find_if(sameID.begin(), sameID.end(), [&](const AssetEntry& file) { return file.Path == lastSeen; });

            // The index must not learn this guess, or the next start would take it for the original
            if (original == sameID.end()) {
                for (size_t i = 1; i < sameID.size(); i++)
                    LOG_ERR("[Asset] %s and %s have the same ID. Using the first, because the original is unknown\n", sameID[0].Path.c_str(), sameID[i].Path.c_str());

                m_Entries[id] = sameID[0];
                return;
            }

            for (const AssetEntry& file : sameID) {
                if (file.Path != original->Path)
                    LOG_WRN("[Asset] %s is a copy of %s, so it is ignored\n", file.Path.c_str(), original->Path.c_str());
            }
        }

        m_Entries[id] = *original;
        lastSeen = original->Path;
    }

    void AssetRegistry::Add(const AssetEntry& entry) {
        m_Entries[entry.Header.ID] = entry;
        m_LastSeen[entry.Header.ID] = entry.Path;
        SaveIndex();
    }

    const AssetEntry* AssetRegistry::Find(const GUID& id) const {
        auto entry = m_Entries.find(id);
        return entry != m_Entries.end() ? &entry->second : nullptr;
    }

    void AssetRegistry::LoadIndex() {
        m_LastSeen.clear();

        std::error_code error;
        std::string text;
        if (!std::filesystem::exists(m_IndexFile, error) || !LoadFile(m_IndexFile, text))
            return;

        try {
            for (const YAML::Node& asset : YAML::Load(text)) {
                GUID id = GUID::FromString(asset[AssetIndexKeys::ID].as<std::string>());
                m_LastSeen[id] = asset[AssetIndexKeys::Path].as<std::string>();
            }
        } catch (const YAML::Exception&) {
            LOG_WRN("[Asset] %s is broken, so it is made again\n", m_IndexFile.u8string().c_str());
            m_LastSeen.clear();
        }
    }

    void AssetRegistry::SaveIndex() const {
        YAML::Emitter out;
        out << YAML::BeginSeq;
        for (const auto& [id, lastSeen] : m_LastSeen) {
            out << YAML::BeginMap;
            out << YAML::Key << AssetIndexKeys::ID << YAML::Value << id.ToString();
            out << YAML::Key << AssetIndexKeys::Path << YAML::Value << lastSeen;
            out << YAML::EndMap;
        }
        out << YAML::EndSeq;

        SaveFile(m_IndexFile, std::string(out.c_str()) + '\n');
    }
}
