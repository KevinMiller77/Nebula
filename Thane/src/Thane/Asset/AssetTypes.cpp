#include "AssetTypes.h"

#include <unordered_map>

namespace Thane {
    static std::unordered_map<std::string, std::function<Ref<Asset>()>>& Types() {
        static std::unordered_map<std::string, std::function<Ref<Asset>()>> types;
        return types;
    }

    void AssetTypes::Register(const std::string& typeName, const std::function<Ref<Asset>()>& create) {
        Types()[typeName] = create;
    }

    Ref<Asset> AssetTypes::Create(const std::string& typeName) {
        auto type = Types().find(typeName);
        return type != Types().end() ? type->second() : nullptr;
    }
}
