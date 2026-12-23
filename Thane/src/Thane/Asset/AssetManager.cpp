#include "AssetManager.h"

#include <unordered_map>

#include <Asset/AssetFile.h>
#include <Asset/AssetRegistry.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace LocalFiles {
        constexpr char Folder[]    = ".thane";
        constexpr char Index[]     = "index";

        constexpr char GitIgnore[] = ".gitignore";
        constexpr char IgnoreAll[] = "*\n";
    }

    struct AssetManagerData {
        std::filesystem::path Folder;
        AssetRegistry Registry;

        std::unordered_map<GUID, std::weak_ptr<Asset>> Loaded;
    };

    static AssetManagerData s_Data;

    static bool IsAssetPath(const std::filesystem::path& path) {
        if (path.is_absolute() || path.has_root_path() || path.extension() != AssetFile::Extension)
            return false;

        // Hidden files aren't scanned, and .. would leave the folder
        for (const std::filesystem::path& part : path) {
            if (part.u8string()[0] == '.')
                return false;
        }

        return true;
    }

    static Ref<Asset> LoadEntry(const AssetEntry& entry) {
        std::weak_ptr<Asset>& loaded = s_Data.Loaded[entry.Header.ID];
        if (Ref<Asset> asset = loaded.lock())
            return asset;

        Ref<Asset> asset = AssetFile::Load(s_Data.Folder / std::filesystem::u8path(entry.Path));
        loaded = asset;

        return asset;
    }

    bool AssetManager::Open(const std::filesystem::path& folder) {
        s_Data = {};

        std::error_code error;
        s_Data.Folder = std::filesystem::canonical(folder, error);
        if (error || !std::filesystem::is_directory(s_Data.Folder, error)) {
            LOG_ERR("[Asset] There is no asset folder at %s\n", folder.u8string().c_str());
            s_Data = {};
            return false;
        }

        std::filesystem::path local = s_Data.Folder.parent_path() / LocalFiles::Folder;
        if (!std::filesystem::exists(local / LocalFiles::GitIgnore, error))
            SaveFile(local / LocalFiles::GitIgnore, LocalFiles::IgnoreAll);

        s_Data.Registry.Scan(s_Data.Folder, local / LocalFiles::Index);
        s_Data.Registry.SaveIndex();

        return true;
    }

    Ref<Asset> AssetManager::LoadByName(const std::string& type, const std::string& codeName) {
        if (const AssetEntry* entry = s_Data.Registry.Find(type, codeName))
            return LoadEntry(*entry);

        std::string closest = s_Data.Registry.ClosestCodeName(type, codeName);
        std::string hint = closest.empty() ? "" : ". The closest is " + closest;
        LOG_ERR("[Asset] No %s has the code name %s%s\n", type.c_str(), codeName.c_str(), hint.c_str());

        return nullptr;
    }

    Ref<Asset> AssetManager::LoadByID(const std::string& type, const GUID& id) {
        const AssetEntry* entry = s_Data.Registry.Find(id);
        if (!entry) {
            LOG_ERR("[Asset] No %s has the ID %s\n", type.c_str(), id.ToString().c_str());
            return nullptr;
        }

        if (entry->Header.Type != type) {
            LOG_ERR("[Asset] %s is a %s, not a %s\n", entry->Path.c_str(), entry->Header.Type.c_str(), type.c_str());
            return nullptr;
        }

        return LoadEntry(*entry);
    }

    bool AssetManager::Exists(const std::string& type, const std::string& codeName) {
        return s_Data.Registry.Find(type, codeName) != nullptr;
    }

    bool AssetManager::Save(const Ref<Asset>& asset, const std::string& path) {
        if (s_Data.Folder.empty()) {
            LOG_ERR("[Asset] Open an asset folder before saving %s\n", path.c_str());
            return false;
        }

        std::filesystem::path relative = std::filesystem::u8path(path).lexically_normal();
        if (!IsAssetPath(relative)) {
            LOG_ERR("[Asset] %s isn't a path to a %s file inside the asset folder\n", path.c_str(), AssetFile::Extension);
            return false;
        }

        AssetEntry entry { { asset->GetTypeName(), asset->GetTypeVersion(), asset->GetID(), asset->GetCodeName() }, relative.generic_u8string() };

        const AssetEntry* saved = s_Data.Registry.Find(asset->GetID());
        if (saved && saved->Path != entry.Path) {
            LOG_ERR("[Asset] Couldn't save %s, because the asset is already in %s\n", entry.Path.c_str(), saved->Path.c_str());
            return false;
        }

        std::error_code error;
        if (!saved && std::filesystem::exists(s_Data.Folder / relative, error)) {
            LOG_ERR("[Asset] Couldn't save %s, because another file is there\n", entry.Path.c_str());
            return false;
        }

        const AssetEntry* sameName = s_Data.Registry.Find(entry.Header.Type, entry.Header.CodeName);
        if (sameName && sameName->Header.ID != asset->GetID()) {
            LOG_ERR("[Asset] Couldn't save %s, because %s already has the code name %s\n", entry.Path.c_str(), sameName->Path.c_str(), entry.Header.CodeName.c_str());
            return false;
        }

        if (!AssetFile::Save(*asset, s_Data.Folder / relative))
            return false;

        s_Data.Registry.Add(entry);
        s_Data.Registry.SaveIndex();
        s_Data.Loaded[asset->GetID()] = asset;

        return true;
    }
}
