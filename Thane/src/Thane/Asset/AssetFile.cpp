#include "AssetFile.h"

#include <fstream>
#include <sstream>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetTypes.h>
#include <Asset/BinaryAssetFile.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    StrKey( Thebble     );
    StrKey( Type        );
    StrKey( TypeVersion );

    StrKey( Id          );
    StrKey( CodeName    );

    StrKey( Data        );

    namespace GitMergeMarkers {
        constexpr char Ours[]   = "<<<<<<< ";
        constexpr char Theirs[] = ">>>>>>> ";
    }

    static constexpr char s_GitLFSPointer[] = "version https://git-lfs";

    static bool StartsWith(const std::string& text, const std::string& start) {
        return text.compare(0, start.size(), start) == 0;
    }

    static bool StartsWithKey(const std::string& line, const char* key) {
        return StartsWith(line, std::string(key) + ':');
    }

    static void LogError(const std::filesystem::path& path, const std::string& problem) {
        LOG_ERR("[Asset] %s: %s\n", path.u8string().c_str(), problem.c_str());
    }

    static std::optional<std::string> ReadText(std::istream& file, const std::filesystem::path& path, bool headerOnly) {
        std::string text, line;

        while (std::getline(file, line)) {
            if (text.empty() && StartsWith(line, s_GitLFSPointer)) {
                LogError(path, "hasn't been downloaded from Git LFS. Run `git lfs pull`");
                return std::nullopt;
            }

            if (text.empty() && !StartsWithKey(line, StrKey::Thebble)) {
                LogError(path, "isn't an asset file");
                return std::nullopt;
            }

            if (StartsWith(line, GitMergeMarkers::Ours) || StartsWith(line, GitMergeMarkers::Theirs)) {
                LogError(path, "has an unfinished git merge in it");
                return std::nullopt;
            }

            if (headerOnly && StartsWithKey(line, StrKey::Data))
                break;

            text += line + '\n';
        }

        if (text.empty()) {
            LogError(path, "is empty");
            return std::nullopt;
        }

        return text;
    }

    static std::optional<std::string> ReadThebble(const std::filesystem::path& path, std::vector<BinaryAssetChunk>* chunks) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            LogError(path, "couldn't be opened");
            return std::nullopt;
        }

        if (!BinaryAssetFile::IsBinary(file))
            return ReadText(file, path, !chunks);

        std::string yaml;
        if (!BinaryAssetFile::Read(file, yaml, chunks)) {
            LogError(path, "is broken, or was saved by a newer version of Thane");
            return std::nullopt;
        }

        std::istringstream text(yaml);
        return ReadText(text, path, !chunks);
    }

    static std::optional<AssetHeader> ParseHeader(const YAML::Node& root, const std::filesystem::path& path) {
        uint32_t format = root[StrKey::Thebble].as<uint32_t>();
        if (format > AssetFile::FormatVersion) {
            LogError(path, "was saved by a newer version of Thane");
            return std::nullopt;
        }

        AssetHeader header;
        header.Type = root[StrKey::Type].as<std::string>();
        header.TypeVersion = root[StrKey::TypeVersion].as<uint32_t>();
        header.ID = GUID::FromString(root[StrKey::Id].as<std::string>());
        header.CodeName = ReadText(root[StrKey::CodeName]);

        if (!header.ID.IsValid()) {
            LogError(path, "has a broken ID");
            return std::nullopt;
        }

        return header;
    }

    static bool WriteThebble(const std::filesystem::path& path, const YAML::Node& root, const std::vector<BinaryAssetChunk>& chunks) {
        YAML::Emitter out;
        out << root;
        if (!out.good()) {
            LogError(path, "couldn't be saved: " + out.GetLastError());
            return false;
        }

        std::string contents = std::string(out.c_str()) + '\n';
        if (!chunks.empty())
            contents = BinaryAssetFile::Write(contents, chunks);

        return SaveFile(path, contents);
    }

    bool AssetFile::HasExtension(const std::filesystem::path& path) {
        return path.extension() == AssetExtensions::Thebble || path.extension() == AssetExtensions::Thicket;
    }

    bool AssetFile::Save(Asset& asset, const std::filesystem::path& path) {
        asset.m_FilePath = path;

        YAML::Node data(YAML::NodeType::Map);
        asset.Serialize(data);

        YAML::Node root;
        root[StrKey::Thebble] = FormatVersion;
        root[StrKey::Type] = asset.GetTypeName();
        root[StrKey::Id] = asset.GetID().ToString();
        if (!asset.GetCodeName().empty())
            root[StrKey::CodeName] = asset.GetCodeName();
        root[StrKey::TypeVersion] = asset.GetTypeVersion();
        root[StrKey::Data] = data;

        std::vector<BinaryAssetChunk> chunks;
        asset.SerializeChunks(chunks);
        if (!WriteThebble(path, root, chunks))
            return false;

        asset.m_Dirty = false;

        return true;
    }

    Ref<Asset> AssetFile::Load(const std::filesystem::path& path) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(path, &chunks);
        if (!text)
            return nullptr;

        try {
            YAML::Node root = YAML::Load(*text);
            std::optional<AssetHeader> header = ParseHeader(root, path);
            if (!header)
                return nullptr;

            Ref<Asset> asset = AssetTypes::Create(header->Type);
            if (!asset) {
                LogError(path, "has the unknown type " + header->Type);
                return nullptr;
            }

            if (header->TypeVersion > asset->GetTypeVersion()) {
                LogError(path, "holds a newer version of " + header->Type);
                return nullptr;
            }

            asset->m_FilePath = path;

            if (!asset->Deserialize(root[StrKey::Data], header->TypeVersion) ||
                !asset->DeserializeChunks(std::move(chunks), header->TypeVersion)) {
                LogError(path, "has data that isn't a valid " + header->Type);
                return nullptr;
            }

            asset->m_ID = header->ID;
            asset->m_CodeName = header->CodeName;
            asset->m_Dirty = false;

            return asset;
        } catch (const YAML::Exception& error) {
            LogError(path, error.what());
            return nullptr;
        }
    }

    std::optional<AssetHeader> AssetFile::ReadHeader(const std::filesystem::path& path) {
        std::optional<std::string> text = ReadThebble(path, nullptr);
        if (!text)
            return std::nullopt;

        try {
            return ParseHeader(YAML::Load(*text), path);
        } catch (const YAML::Exception& error) {
            LogError(path, error.what());
            return std::nullopt;
        }
    }

    bool AssetFile::ReadData(const std::filesystem::path& path, YAML::Node& data) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(path, &chunks);
        if (!text)
            return false;

        try {
            data.reset(YAML::Load(*text)[StrKey::Data]);
            return true;
        } catch (const YAML::Exception& error) {
            LogError(path, error.what());
            return false;
        }
    }

    bool AssetFile::Copy(const std::filesystem::path& from, const std::filesystem::path& to, const std::string& codeName) {
        std::vector<BinaryAssetChunk> chunks;
        std::optional<std::string> text = ReadThebble(from, &chunks);
        if (!text)
            return false;

        try {
            YAML::Node root = YAML::Load(*text);
            if (!ParseHeader(root, from))
                return false;

            root[StrKey::Id] = GUID::Generate().ToString();
            if (root[StrKey::CodeName])
                root[StrKey::CodeName] = codeName;

            return WriteThebble(to, root, chunks);
        } catch (const YAML::Exception& error) {
            LogError(from, error.what());
            return false;
        }
    }
}
