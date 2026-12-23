#pragma once

#include <functional>
#include <string>

#include <Asset/Asset.h>
#include <Core/Ref.h>

namespace Thane {
    class AssetTypes {
    public:
        template<typename T>
        static void Register() {
            Register(T::TypeName, [] { return CreateRef<T>(); });
        }

        static void RegisterEngineTypes();

        static Ref<Asset> Create(const std::string& typeName);

    private:
        static void Register(const std::string& typeName, const std::function<Ref<Asset>()>& create);
    };
}
