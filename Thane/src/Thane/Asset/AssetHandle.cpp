#include "AssetHandle.h"

#include <algorithm>

namespace Thane {
    static std::vector<const AssetDeclaration*>& Declarations() {
        static std::vector<const AssetDeclaration*> declarations;
        return declarations;
    }

    AssetDeclaration::AssetDeclaration(const std::string& type, const std::string& codeName, const std::string& source)
        : Type(type), CodeName(codeName), Source(source) {
        Declarations().push_back(this);
    }

    AssetDeclaration::~AssetDeclaration() {
        std::vector<const AssetDeclaration*>& all = Declarations();
        all.erase(std::find(all.begin(), all.end(), this));
    }

    const std::vector<const AssetDeclaration*>& AssetDeclaration::GetAll() {
        return Declarations();
    }
}
