#include "AssetRegistry.h"

#include <algorithm>
#include <numeric>

#include <yaml-cpp/yaml.h>

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace AssetIndexKeys {
        constexpr char ID[]             = "Id";
        constexpr char Path[]           = "Path";
        constexpr char CodeName[]       = "CodeName";

        constexpr char SourceSize[]     = "SourceSize";
        constexpr char SourceModified[] = "SourceModified";
        constexpr char SourcePath[]     = "SourcePath";
    }

    static bool IsHidden(const std::filesystem::path& path) {
        return path.filename().u8string()[0] == '.';
    }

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

    static size_t EditDistance(const std::string& from, const std::string& to) {
        std::vector<size_t> row(to.size() + 1);
        std::iota(row.begin(), row.end(), 0);

        for (size_t i = 0; i < from.size(); i++) {
            size_t diagonal = row[0];
            row[0] = i + 1;

            for (size_t j = 0; j < to.size(); j++) {
                size_t changed = diagonal + (from[i] != to[j]);
                diagonal = row[j + 1];
                row[j + 1] = std::min({ changed, row[j] + 1, diagonal + 1 });
            }
        }

        return row.back();
    }

    void AssetRegistry::Scan(const std::filesystem::path& folder, const std::filesystem::path& indexFile) {
        m_Entries.clear();
        m_IDByTypeAndCodeName.clear();

        m_IndexFile = indexFile;
        LoadIndex();

        std::vector<AssetEntry> files = ReadHeaders(folder);

        std::map<GUID, std::vector<AssetEntry>> filesByID;
        for (const AssetEntry& file : files)
            filesByID[file.Header.ID].push_back(file);

        for (const auto& [id, sameID] : filesByID)
            AddOriginal(sameID);

        for (auto asset = m_LastSeen.begin(); asset != m_LastSeen.end();)
            asset = Find(asset->first) ? std::next(asset) : m_LastSeen.erase(asset);

        for (const AssetEntry& file : files) {
            if (Find(file.Header.ID)->Path == file.Path)
                ClaimCodeName(file);
        }

        for (const auto& [id, entry] : m_Entries)
            m_LastSeen[id].CodeName = Find(entry.Header.Type, entry.Header.CodeName) == &entry ? entry.Header.CodeName : "";
    }

    void AssetRegistry::AddOriginal(const std::vector<AssetEntry>& sameID) {
        const GUID& id = sameID[0].Header.ID;
        LastSeen& lastSeen = m_LastSeen[id];

        auto original = sameID.begin();
        if (sameID.size() > 1) {
            original = std::find_if(sameID.begin(), sameID.end(), [&](const AssetEntry& file) { return file.Path == lastSeen.Path; });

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
        lastSeen.Path = original->Path;
    }

    void AssetRegistry::ClaimCodeName(const AssetEntry& entry) {
        const std::string& name = entry.Header.CodeName;
        if (name.empty())
            return;

        GUID& owner = m_IDByTypeAndCodeName[{ entry.Header.Type, name }];
        if (!owner.IsValid()) {
            owner = entry.Header.ID;
            return;
        }

        LOG_ERR("[Asset] %s and %s are both a %s with the code name %s\n",
                m_Entries[owner].Path.c_str(), entry.Path.c_str(), entry.Header.Type.c_str(), name.c_str());

        if (m_LastSeen[entry.Header.ID].CodeName == name && m_LastSeen[owner].CodeName != name)
            owner = entry.Header.ID;
    }

    void AssetRegistry::Add(const AssetEntry& entry) {
        const GUID& id = entry.Header.ID;

        if (const AssetEntry* old = Find(id)) {
            auto name = m_IDByTypeAndCodeName.find({ old->Header.Type, old->Header.CodeName });
            if (name != m_IDByTypeAndCodeName.end() && name->second == id)
                m_IDByTypeAndCodeName.erase(name);
        }

        m_Entries[id] = entry;
        if (!entry.Header.CodeName.empty())
            m_IDByTypeAndCodeName[{ entry.Header.Type, entry.Header.CodeName }] = id;

        m_LastSeen[id].Path = entry.Path;
        m_LastSeen[id].CodeName = entry.Header.CodeName;
    }

    const AssetEntry* AssetRegistry::Find(const GUID& id) const {
        auto entry = m_Entries.find(id);
        return entry != m_Entries.end() ? &entry->second : nullptr;
    }

    const AssetEntry* AssetRegistry::Find(const std::string& type, const std::string& codeName) const {
        auto id = m_IDByTypeAndCodeName.find({ type, codeName });
        return id != m_IDByTypeAndCodeName.end() ? Find(id->second) : nullptr;
    }

    std::string AssetRegistry::ClosestCodeName(const std::string& type, const std::string& codeName) const {
        std::string closest;
        size_t closestDistance = SIZE_MAX;

        for (const auto& [key, id] : m_IDByTypeAndCodeName) {
            size_t distance = EditDistance(codeName, key.second);
            if (key.first == type && distance < closestDistance) {
                closest = key.second;
                closestDistance = distance;
            }
        }

        return closest;
    }

    FileStamp AssetRegistry::GetSourceStamp(const GUID& id) const {
        auto lastSeen = m_LastSeen.find(id);
        return lastSeen != m_LastSeen.end() ? lastSeen->second.Source : FileStamp();
    }

    void AssetRegistry::SetSourceStamp(const GUID& id, const FileStamp& source) {
        m_LastSeen[id].Source = source;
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
                LastSeen& lastSeen = m_LastSeen[id];
                lastSeen.Path = asset[AssetIndexKeys::Path].as<std::string>();
                lastSeen.CodeName = asset[AssetIndexKeys::CodeName].as<std::string>("");
                lastSeen.Source.Size = asset[AssetIndexKeys::SourceSize].as<uint64_t>(0);
                lastSeen.Source.Modified = asset[AssetIndexKeys::SourceModified].as<int64_t>(0);
                lastSeen.Source.Path = asset[AssetIndexKeys::SourcePath].as<std::string>("");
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
            out << YAML::Key << AssetIndexKeys::Path << YAML::Value << lastSeen.Path;
            if (!lastSeen.CodeName.empty())
                out << YAML::Key << AssetIndexKeys::CodeName << YAML::Value << lastSeen.CodeName;
            if (!(lastSeen.Source == FileStamp())) {
                out << YAML::Key << AssetIndexKeys::SourceSize << YAML::Value << lastSeen.Source.Size;
                out << YAML::Key << AssetIndexKeys::SourceModified << YAML::Value << lastSeen.Source.Modified;
                out << YAML::Key << AssetIndexKeys::SourcePath << YAML::Value << lastSeen.Source.Path;
            }
            out << YAML::EndMap;
        }
        out << YAML::EndSeq;

        SaveFile(m_IndexFile, std::string(out.c_str()) + '\n');
    }
}
