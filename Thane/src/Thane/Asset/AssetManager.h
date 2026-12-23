#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    class AssetManager {
    public:
        static bool Open(const std::filesystem::path& project, const std::filesystem::path& rawFolder, const std::filesystem::path& assetFolder = "assets");

        static const std::filesystem::path& GetRawFolder();

        template<typename T>
        static Ref<T> Load(const std::string& codeName) { return OrEmpty<T>(LoadByName(T::TypeName, codeName)); }
        template<typename T>
        static Ref<T> Load(const GUID& id) { return OrEmpty<T>(LoadByID(T::TypeName, id)); }

        template<typename T>
        static bool Exists(const std::string& codeName) { return Exists(T::TypeName, codeName); }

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
