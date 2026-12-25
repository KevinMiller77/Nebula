#pragma once

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <Utils/EnumNames.h>
#include <Utils/Fields.h>
#include <Utils/Logging.h>
#include <Utils/TypeName.h>

namespace Thane {
    template<typename T>
    inline std::map<std::string, T> s_RenamedValues;

    template<typename T>
    inline std::map<std::string, std::string> s_RenamedFields;

    template<typename T>
    void RenamedValue(const std::string& oldName, T value) {
        if (T current; FindByName(GetEnumNames<T>(), oldName, current)) {
            LOG_ERR("[Storage] RenamedValue: %s still has a value %s\n", std::string(GetCompilerTypeName<T>()).c_str(), oldName.c_str());
            return;
        }

        s_RenamedValues<T>[oldName] = value;
    }

    template<HasFields T>
    void RenamedField(const std::string& oldField, const std::string& newField) {
        const std::string oldName(GetSavedName(oldField)), newName(GetSavedName(newField));
        const std::vector<std::string> names = GetSavedNames<T>();
        const std::string type(GetCompilerTypeName<T>());

        if (std::ranges::find(names, oldName) != names.end())
            LOG_ERR("[Storage] RenamedField: %s still has a field %s\n", type.c_str(), oldName.c_str());
        else if (std::ranges::find(names, newName) == names.end())
            LOG_ERR("[Storage] RenamedField: %s has no saved field %s\n", type.c_str(), newName.c_str());
        else
            s_RenamedFields<T>[oldName] = newName;
    }
}
