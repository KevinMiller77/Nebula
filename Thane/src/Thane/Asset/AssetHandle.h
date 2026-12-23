#pragma once

#include <string>
#include <type_traits>
#include <vector>

#include <Asset/AssetManager.h>
#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>

namespace Thane {
    class AssetDeclaration {
    public:
        const std::string Type;
        const std::string CodeName;
        const std::string Source;

        AssetDeclaration(const AssetDeclaration&) = delete;
        AssetDeclaration& operator=(const AssetDeclaration&) = delete;

        static const std::vector<const AssetDeclaration*>& GetAll();

    protected:
        AssetDeclaration(const std::string& type, const std::string& codeName, const std::string& source);
        ~AssetDeclaration();
    };

    template<typename T>
    class AssetHandle : public AssetDeclaration {
        static_assert(std::is_base_of_v<ImportedAsset, T>);

    public:
        AssetHandle(const std::string& codeName, const std::string& source) : AssetDeclaration(T::TypeName, codeName, T::SourcePath(source)) {}

        Ref<T> Load() const { return AssetManager::Load<T>(CodeName); }
    };
}
