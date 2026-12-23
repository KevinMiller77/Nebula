#pragma once

#include <string>
#include <type_traits>
#include <vector>

#include <Asset/AssetManager.h>
#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>

namespace Thane {
    // An asset the game's code says exists. AssetManager::Open() imports the ones that are new or changed
    class AssetDeclaration {
    public:
        const std::string Type;
        const std::string CodeName;
        // The file to import, from the asset folder or a full path
        const std::string Source;

        AssetDeclaration(const AssetDeclaration&) = delete;
        AssetDeclaration& operator=(const AssetDeclaration&) = delete;

        static const std::vector<const AssetDeclaration*>& GetAll();

    protected:
        AssetDeclaration(const std::string& type, const std::string& codeName, const std::string& source);
        ~AssetDeclaration();
    };

    // Declare each asset once, in a header:
    //     inline const AssetHandle<TextureAsset> Tree { "Tree", "textures/tree.png" };
    template<typename T>
    class AssetHandle : public AssetDeclaration {
        static_assert(std::is_base_of_v<ImportedAsset, T>);

    public:
        AssetHandle(const std::string& codeName, const std::string& source) : AssetDeclaration(T::TypeName, codeName, source) {}

        Ref<T> Load() const { return AssetManager::Load<T>(CodeName); }
    };
}
