#pragma once

#include <functional>
#include <string>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    // The asset types that files can hold. Games register their own beside the engine's
    class AssetTypes {
    public:
        template<typename T>
        static void Register() {
            Register(T::TypeName, [] { return CreateRef<T>(); });
        }

        // Null if the type isn't registered
        static Ref<Asset> Create(const std::string& typeName);

    private:
        static void Register(const std::string& typeName, const std::function<Ref<Asset>()>& create);
    };
}
