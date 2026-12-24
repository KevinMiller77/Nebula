#include "AssetManager.h"

#include <optional>
#include <set>
#include <unordered_map>
#include <vector>

#include <Asset/AssetFile.h>
#include <Asset/AssetHandle.h>
#include <Asset/AssetRegistry.h>
#include <Asset/AssetTypes.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace LocalFiles {
        constexpr char Folder[]    = ".thane";
        constexpr char Index[]     = "index";

        constexpr char GitIgnore[] = ".gitignore";
        constexpr char IgnoreAll[] = "*\n";
    }

    LogStr( NeededByFile, ", needed by " );

    struct AssetManagerData {
        std::filesystem::path Folder;
        std::filesystem::path RawFolder;
        AssetRegistry Registry;

        std::unordered_map<GUID, std::weak_ptr<Asset>> Loaded;
        std::vector<std::string> FilesBeingRead;
    };

    static AssetManagerData s_Data;

    static bool StaysInFolder(const std::filesystem::path& path) {
        if (path.empty() || path.has_root_path())
            return false;

        for (const std::filesystem::path& part : path) {
            bool isHiddenOrParent = part.u8string()[0] == '.';
            if (isHiddenOrParent)
                return false;
        }

        return true;
    }

    static bool IsAssetPath(const std::filesystem::path& path) {
        return StaysInFolder(path) && AssetFile::HasExtension(path);
    }

    static bool IsInFolder(const std::filesystem::path& path, const std::filesystem::path& folder) {
        std::filesystem::path relative = path.lexically_relative(folder);
        return !relative.empty() && *relative.begin() != "..";
    }

    static std::string NeededBy() {
        if (s_Data.FilesBeingRead.empty())
            return "";

        return LogStr::NeededByFile + s_Data.FilesBeingRead.back();
    }

    static Ref<Asset> LoadEntry(const AssetEntry& entry) {
        std::weak_ptr<Asset>& loaded = s_Data.Loaded[entry.Header.ID];
        if (Ref<Asset> asset = loaded.lock())
            return asset;

        s_Data.FilesBeingRead.push_back(entry.Path);
        Ref<Asset> asset = AssetFile::Load(s_Data.Folder / std::filesystem::u8path(entry.Path));
        s_Data.FilesBeingRead.pop_back();

        loaded = asset;

        return asset;
    }

    static bool SaveAsset(const Ref<Asset>& asset, const std::string& path) {
        if (s_Data.Folder.empty()) {
            LOG_ERR("[Asset] Open a project before saving %s\n", path.c_str());
            return false;
        }

        std::filesystem::path relative = std::filesystem::u8path(path).lexically_normal();
        if (!IsAssetPath(relative) || relative.extension() != asset->GetExtension()) {
            LOG_ERR("[Asset] %s isn't a path to a %s file inside the asset folder\n", path.c_str(), asset->GetExtension());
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
        s_Data.Loaded[asset->GetID()] = asset;

        return true;
    }

    static std::optional<FileStamp> GetFileStamp(const std::filesystem::path& file) {
        std::error_code error;
        FileStamp stamp;

        stamp.Size = std::filesystem::file_size(file, error);
        if (error)
            return std::nullopt;

        stamp.Modified = std::filesystem::last_write_time(file, error).time_since_epoch().count();
        if (error)
            return std::nullopt;

        return stamp;
    }

    static std::optional<FileStamp> GetFolderStamp(const std::filesystem::path& folder) {
        std::set<std::filesystem::path> files;

        std::error_code error;
        for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
            if (file->is_regular_file())
                files.insert(file->path());
        }

        if (error)
            return std::nullopt;

        FileStamp total;
        uint64_t mixed = 0;
        for (const std::filesystem::path& path : files) {
            FileStamp stamp = GetFileStamp(path).value_or(FileStamp());
            total.Size += stamp.Size;

            for (uint64_t part : { (uint64_t)std::hash<std::string>()(path.filename().u8string()), stamp.Size, (uint64_t)stamp.Modified })
                mixed = mixed * 31 + part;
        }
        total.Modified = (int64_t)mixed;

        return total;
    }

    static std::optional<FileStamp> GetStamp(const std::filesystem::path& source) {
        std::error_code error;
        return std::filesystem::is_directory(source, error) ? GetFolderStamp(source) : GetFileStamp(source);
    }

    static std::string NewAssetPath(const std::filesystem::path& source, const std::string& codeName) {
        std::filesystem::path name = std::filesystem::u8path(codeName + AssetExtensions::Thebble);
        std::filesystem::path folder = source.lexically_normal().lexically_relative(s_Data.RawFolder).parent_path();
        std::filesystem::path path = folder / name;

        return (IsAssetPath(path) ? path : name).generic_u8string();
    }

    static bool ImportInto(const Ref<ImportedAsset>& asset, const std::filesystem::path& source, const FileStamp& stamp, std::string path) {
        if (!asset->Import(source))
            return false;

        if (asset->IsDirty()) {
            if (const AssetEntry* entry = s_Data.Registry.Find(asset->GetID()))
                path = entry->Path;
            else if (path.empty())
                path = NewAssetPath(source, asset->GetCodeName());

            if (!SaveAsset(asset, path))
                return false;

            LOG_INF("[Asset] Imported %s into %s\n", source.u8string().c_str(), path.c_str());
        }

        s_Data.Registry.SetSourceStamp(asset->GetID(), stamp);

        return true;
    }

    static void ImportIfChanged(const AssetDeclaration& declared) {
        std::filesystem::path source = s_Data.RawFolder / std::filesystem::u8path(declared.Source);
        std::optional<FileStamp> stamp = GetStamp(source);
        if (stamp)
            stamp->Path = declared.Source;

        const AssetEntry* entry = s_Data.Registry.Find(declared.Type, declared.CodeName);

        if (!stamp) {
            if (!entry)
                LOG_ERR("[Asset] There is no %s called %s, and no %s to import it from\n", declared.Type.c_str(), declared.CodeName.c_str(), source.u8string().c_str());
            return;
        }

        if (entry && s_Data.Registry.GetSourceStamp(entry->Header.ID) == *stamp)
            return;

        Ref<ImportedAsset> asset = std::dynamic_pointer_cast<ImportedAsset>(entry ? LoadEntry(*entry) : AssetTypes::Create(declared.Type));
        if (!asset) {
            LOG_ERR("[Asset] Couldn't import %s\n", source.u8string().c_str());
            return;
        }

        asset->SetCodeName(declared.CodeName);
        ImportInto(asset, source, *stamp, "");
    }

    static bool CheckFolder() {
        size_t assetCount = 0;
        std::vector<std::string> otherFiles;

        for (const std::filesystem::path& file : ListVisibleFiles(s_Data.Folder)) {
            if (AssetFile::HasExtension(file))
                assetCount++;
            else
                otherFiles.push_back(file.lexically_relative(s_Data.Folder).generic_u8string());
        }

        std::string folder = s_Data.Folder.u8string(), rawFolder = s_Data.RawFolder.u8string();
        if (assetCount == 0 && !otherFiles.empty()) {
            LOG_ERR("[Asset] %s has %zu files that Thane didn't make, such as %s, so it isn't used. Move them to %s\n", folder.c_str(), otherFiles.size(), otherFiles[0].c_str(), rawFolder.c_str());
            return false;
        }

        for (const std::string& other : otherFiles)
            LOG_WRN("[Asset] %s isn't an asset. Move it from %s to %s\n", other.c_str(), folder.c_str(), rawFolder.c_str());

        return true;
    }

    static void ImportDeclared() {
        std::set<std::pair<std::string, std::string>> names;

        for (const AssetDeclaration* declared : AssetDeclaration::GetAll()) {
            if (names.insert({ declared->Type, declared->CodeName }).second)
                ImportIfChanged(*declared);
            else
                LOG_ERR("[Asset] Two handles declare a %s called %s. %s is ignored\n", declared->Type.c_str(), declared->CodeName.c_str(), declared->Source.c_str());
        }
    }

    bool AssetManager::Open(const std::filesystem::path& project, const std::filesystem::path& rawFolder, const std::filesystem::path& assetFolder) {
        s_Data = {};

        std::error_code error;
        std::filesystem::path root = std::filesystem::canonical(project, error);
        if (error || !std::filesystem::is_directory(root, error)) {
            LOG_ERR("[Asset] There is no project folder at %s\n", project.u8string().c_str());
            return false;
        }

        if (!StaysInFolder(assetFolder)) {
            LOG_ERR("[Asset] The asset folder has to be inside the project, and \"%s\" isn't\n", assetFolder.u8string().c_str());
            return false;
        }

        std::filesystem::path folder = (root / assetFolder).lexically_normal();
        std::filesystem::path raw = (root / rawFolder).lexically_normal();
        if (IsInFolder(raw, folder)) {
            LOG_ERR("[Asset] The raw folder can't be inside the asset folder %s\n", folder.u8string().c_str());
            return false;
        }

        std::filesystem::create_directories(folder, error);
        if (error) {
            LOG_ERR("[Asset] Couldn't create %s: %s\n", folder.u8string().c_str(), error.message().c_str());
            return false;
        }

        s_Data.Folder = folder;
        s_Data.RawFolder = raw;

        if (!CheckFolder()) {
            s_Data = {};
            return false;
        }

        std::filesystem::path local = root / LocalFiles::Folder;
        if (!std::filesystem::exists(local / LocalFiles::GitIgnore, error))
            SaveFile(local / LocalFiles::GitIgnore, LocalFiles::IgnoreAll);

        s_Data.Registry.Scan(s_Data.Folder, local / LocalFiles::Index);
        ImportDeclared();
        s_Data.Registry.SaveIndex();

        return true;
    }

    const std::filesystem::path& AssetManager::GetAssetFolder() {
        return s_Data.Folder;
    }

    const std::filesystem::path& AssetManager::GetRawFolder() {
        return s_Data.RawFolder;
    }

    std::vector<AssetEntry> AssetManager::GetAll() {
        return s_Data.Registry.GetAll();
    }

    Ref<Asset> AssetManager::Load(const AssetEntry& entry) {
        return LoadEntry(entry);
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
            LOG_ERR("[Asset] No %s has the ID %s%s\n", type.c_str(), id.ToString().c_str(), NeededBy().c_str());
            return nullptr;
        }

        if (entry->Header.Type != type) {
            LOG_ERR("[Asset] %s is a %s, not a %s%s\n", entry->Path.c_str(), entry->Header.Type.c_str(), type.c_str(), NeededBy().c_str());
            return nullptr;
        }

        return LoadEntry(*entry);
    }

    bool AssetManager::Exists(const std::string& type, const std::string& codeName) {
        return s_Data.Registry.Find(type, codeName) != nullptr;
    }

    bool AssetManager::Exists(const std::string& type, const GUID& id) {
        const AssetEntry* entry = s_Data.Registry.Find(id);
        return entry && entry->Header.Type == type;
    }

    bool AssetManager::Save(const Ref<Asset>& asset, const std::string& path) {
        if (!SaveAsset(asset, path))
            return false;

        s_Data.Registry.SaveIndex();

        return true;
    }

    bool AssetManager::Copy(const std::string& from, const std::string& to) {
        std::filesystem::path source = s_Data.Folder / std::filesystem::u8path(from);
        std::filesystem::path relative = std::filesystem::u8path(to).lexically_normal();
        std::filesystem::path target = s_Data.Folder / relative;

        std::optional<AssetHeader> header = AssetFile::ReadHeader(source);
        if (!header)
            return false;

        if (!IsAssetPath(relative) || relative.extension() != source.extension()) {
            LOG_ERR("[Asset] %s isn't a path to a %s file inside the asset folder\n", to.c_str(), source.extension().u8string().c_str());
            return false;
        }

        std::error_code error;
        if (std::filesystem::exists(target, error)) {
            std::optional<AssetHeader> existing = AssetFile::ReadHeader(target);
            bool isCopyWithoutID = existing && existing->ID == header->ID && !std::filesystem::equivalent(source, target, error);
            if (!isCopyWithoutID) {
                LOG_ERR("[Asset] Couldn't copy %s to %s, because another file is there\n", from.c_str(), to.c_str());
                return false;
            }

            source = target;
        }

        std::string codeName = relative.stem().u8string();
        const AssetEntry* sameName = s_Data.Registry.Find(header->Type, codeName);
        if (!header->CodeName.empty() && sameName) {
            LOG_ERR("[Asset] Couldn't copy %s to %s, because %s already has the code name %s\n", from.c_str(), to.c_str(), sameName->Path.c_str(), codeName.c_str());
            return false;
        }

        if (!AssetFile::Copy(source, target, codeName))
            return false;

        s_Data.Registry.Add({ *AssetFile::ReadHeader(target), relative.generic_u8string() });
        s_Data.Registry.SaveIndex();

        return true;
    }

    bool AssetManager::Import(const Ref<ImportedAsset>& asset, const std::filesystem::path& source, const std::string& path) {
        std::error_code error;
        std::filesystem::path file = std::filesystem::weakly_canonical(source, error);

        std::optional<FileStamp> stamp = GetStamp(file);
        if (!stamp) {
            LOG_ERR("[Asset] There is no %s to import\n", source.u8string().c_str());
            return false;
        }
        stamp->Path = file.lexically_proximate(s_Data.RawFolder).generic_u8string();

        if (!ImportInto(asset, file, *stamp, path))
            return false;

        s_Data.Registry.SaveIndex();

        return true;
    }

    std::filesystem::path AssetManager::GetSource(const GUID& id) {
        std::string source = s_Data.Registry.GetSourceStamp(id).Path;
        return source.empty() ? std::filesystem::path() : (s_Data.RawFolder / std::filesystem::u8path(source)).lexically_normal();
    }
}
