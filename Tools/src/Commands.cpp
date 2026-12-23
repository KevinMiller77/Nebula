#include "Commands.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <vector>

#include <Animation/Flipbook.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/FontAsset.h>
#include <Asset/ShaderAsset.h>
#include <Asset/TextureAsset.h>
#include <Audio/Sound.h>
#include <Core/ProjectSettings.h>
#include <Graphics/Mesh.h>
#include <Utils/Logging.h>

#include "NewGame.h"
#include "ProjectCheck.h"

namespace Thane {
    static const std::map<std::string, std::string> s_TypeByExtension = {
        { ".png", TextureAsset::TypeName },
        { ".jpg", TextureAsset::TypeName },
        { ".jpeg", TextureAsset::TypeName },
        { ".bmp", TextureAsset::TypeName },
        { ".tga", TextureAsset::TypeName },

        { ".ttf", FontAsset::TypeName },
        { ".otf", FontAsset::TypeName },

        { ".wav", Sound::TypeName },
        { ".mp3", Sound::TypeName },
        { ".flac", Sound::TypeName },

        { ".obj", Mesh::TypeName },

        { ShaderExtensions::Metal, ShaderAsset::TypeName },
        { ShaderExtensions::OpenGL, ShaderAsset::TypeName },
    };

    static std::filesystem::path FindProjectFile(const std::filesystem::path& start) {
        std::error_code error;
        std::filesystem::path place = std::filesystem::weakly_canonical(start.empty() ? "." : start, error);
        if (std::filesystem::is_regular_file(place, error) && place.extension() == ProjectSettings::Extension)
            return place;

        for (std::filesystem::path folder = place; ; folder = folder.parent_path()) {
            std::vector<std::filesystem::path> files;
            for (std::filesystem::directory_iterator file(folder, error), end; !error && file != end; file.increment(error)) {
                if (file->path().extension() == ProjectSettings::Extension && file->is_regular_file(error))
                    files.push_back(file->path());
            }

            if (files.size() == 1)
                return files[0];

            if (files.size() > 1) {
                LOG_ERR("[Tools] %s has more than one project. Name the one to use\n", folder.u8string().c_str());
                return {};
            }

            if (folder == folder.parent_path())
                break;
        }

        LOG_ERR("[Tools] There is no %s file in %s or above it\n", ProjectSettings::Extension, place.u8string().c_str());

        return {};
    }

    static bool LoadProject(const std::filesystem::path& start, ProjectSettings& project) {
        std::filesystem::path file = FindProjectFile(start);
        if (file.empty())
            return false;

        project = ProjectSettings::Load(file);

        return !project.Folder.empty();
    }

    static bool OpenProject() {
        ProjectSettings project;
        return LoadProject({}, project) && AssetManager::Open(project.Folder, project.RawFolder, project.AssetFolder);
    }

    static std::string PathInAssets(const std::filesystem::path& typed) {
        const std::filesystem::path& folder = AssetManager::GetAssetFolder();

        std::error_code error;
        std::filesystem::path relative = std::filesystem::weakly_canonical(std::filesystem::absolute(typed, error), error).lexically_relative(folder);
        bool isInside = !relative.empty() && *relative.begin() != "..";

        return (isInside ? relative : typed).generic_u8string();
    }

    static std::string WithExtension(const std::string& path, const std::string& extension) {
        return std::filesystem::u8path(path).extension() == extension ? path : path + extension;
    }

    static std::string FindAssetFile(const std::filesystem::path& typed) {
        std::string path = PathInAssets(typed);

        for (const std::string& name : { path, path + AssetExtensions::Thebble, path + AssetExtensions::Thicket }) {
            std::error_code error;
            if (std::filesystem::is_regular_file(AssetManager::GetAssetFolder() / std::filesystem::u8path(name), error))
                return name;
        }

        LOG_ERR("[Tools] There is no asset %s\n", path.c_str());

        return "";
    }

    static std::string FindImportType(const std::filesystem::path& source) {
        std::error_code error;
        if (std::filesystem::is_directory(source, error))
            return Flipbook::TypeName;

        std::string extension = source.extension().u8string();
        std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return (char)std::tolower(c); });

        auto type = s_TypeByExtension.find(extension);
        if (type != s_TypeByExtension.end())
            return type->second;

        LOG_ERR("[Tools] Thane can't import %s files\n", extension.c_str());

        return "";
    }

    static bool NeedsGame(const std::string& type) {
        if (type != ShaderAsset::TypeName)
            return false;

        LOG_ERR("[Tools] Only a running game can import a shader, because compiling it needs the GPU. Give the game an AssetHandle for it\n");

        return true;
    }

    bool Commands::New(const std::string& name) {
        std::string target = NewGame::TargetName(name);
        if (target.empty()) {
            LOG_ERR("[Tools] A game's name needs a letter or number, and can't be Thane\n");
            return false;
        }

        std::error_code error;
        std::filesystem::path folder = std::filesystem::absolute(target, error);
        if (std::filesystem::exists(folder, error)) {
            LOG_ERR("[Tools] %s is already there\n", folder.u8string().c_str());
            return false;
        }

        if (!NewGame::WriteFiles(folder, name) || !NewGame::DownloadEngine(folder))
            return false;

        printf("Made %s. To run it on a Mac:\n\n  cd %s\n  Thane/scripts/premake.sh gmake\n  make -j8\n  bin/Debug/macosxARM64/%s/%s\n\n", name.c_str(), target.c_str(), target.c_str(), target.c_str());
        printf("On Windows, run Thane\\scripts\\premake.ps1 vs2026 and open %s.slnx\n", target.c_str());

        return true;
    }

    bool Commands::Import(const std::filesystem::path& source, const std::filesystem::path& to) {
        std::error_code error;
        std::filesystem::path file = std::filesystem::canonical(source, error);
        if (error) {
            LOG_ERR("[Tools] There is no %s\n", source.u8string().c_str());
            return false;
        }

        std::string type = FindImportType(file);
        if (type.empty() || NeedsGame(type) || !OpenProject())
            return false;

        Ref<ImportedAsset> asset = std::dynamic_pointer_cast<ImportedAsset>(AssetTypes::Create(type));
        std::string path = to.empty() ? "" : WithExtension(PathInAssets(to), asset->GetExtension());
        asset->SetCodeName((path.empty() ? file : std::filesystem::u8path(path)).stem().u8string());

        return AssetManager::Import(asset, file, path);
    }

    bool Commands::Reimport(const std::filesystem::path& typed, const std::filesystem::path& source) {
        if (!OpenProject())
            return false;

        std::string path = FindAssetFile(typed);
        if (path.empty())
            return false;

        std::vector<AssetEntry> assets = AssetManager::GetAll();
        auto entry = std::find_if(assets.begin(), assets.end(), [&](const AssetEntry& asset) { return asset.Path == path; });
        if (entry == assets.end()) {
            LOG_ERR("[Tools] %s is a copy of another asset. Give it its own ID with thane copy first\n", path.c_str());
            return false;
        }

        if (NeedsGame(entry->Header.Type))
            return false;

        Ref<ImportedAsset> asset = std::dynamic_pointer_cast<ImportedAsset>(AssetManager::Load(*entry));
        if (!asset) {
            LOG_ERR("[Tools] %s wasn't imported from a file\n", path.c_str());
            return false;
        }

        std::filesystem::path file = source.empty() ? AssetManager::GetSource(asset->GetID()) : source;
        if (file.empty()) {
            LOG_ERR("[Tools] This computer doesn't know which file %s came from. Name it after the asset\n", path.c_str());
            return false;
        }

        if (!AssetManager::Import(asset, file))
            return false;

        printf("%s is up to date\n", path.c_str());

        return true;
    }

    bool Commands::Copy(const std::filesystem::path& typed, const std::filesystem::path& to) {
        if (!OpenProject())
            return false;

        std::string from = FindAssetFile(typed);
        if (from.empty())
            return false;

        std::string target = WithExtension(PathInAssets(to), std::filesystem::u8path(from).extension().u8string());
        if (!AssetManager::Copy(from, target))
            return false;

        printf("%s is now its own asset\n", target.c_str());

        return true;
    }

    bool Commands::Check(const std::filesystem::path& place) {
        ProjectSettings project;
        if (!LoadProject(place, project))
            return false;

        size_t problems = CountProblems(project);
        printf("%s has %zu problem%s\n", project.Name.c_str(), problems, problems == 1 ? "" : "s");

        return problems == 0;
    }
}
