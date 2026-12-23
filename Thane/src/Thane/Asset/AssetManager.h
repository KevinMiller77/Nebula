#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    // Loads and saves the assets of one folder, wherever in it the files are
    class AssetManager {
    public:
        // Finds every asset in the folder, and imports what an AssetHandle declares if it is new or changed.
        // What this computer remembers goes in .thane, beside the folder
        static bool Open(const std::filesystem::path& folder);

        // An asset in use is loaded once and shared.
        // If it can't be loaded, the error is logged and an empty asset is returned, never null
        template<typename T>
        static Ref<T> Load(const std::string& codeName) { return OrEmpty<T>(LoadByName(T::TypeName, codeName)); }
        template<typename T>
        static Ref<T> Load(const GUID& id) { return OrEmpty<T>(LoadByID(T::TypeName, id)); }

        template<typename T>
        static bool Exists(const std::string& codeName) { return Exists(T::TypeName, codeName); }

        // The path is inside the folder, such as "Sprites/Tree.thebble". Never replaces another asset
        static bool Save(const Ref<Asset>& asset, const std::string& path);

    private:
        static Ref<Asset> LoadByName(const std::string& type, const std::string& codeName);
        static Ref<Asset> LoadByID(const std::string& type, const GUID& id);
        static bool Exists(const std::string& type, const std::string& codeName);

        template<typename T>
        static Ref<T> OrEmpty(const Ref<Asset>& asset) {
            Ref<T> typed = std::dynamic_pointer_cast<T>(asset);
            return typed ? typed : CreateRef<T>();
        }
    };
}
