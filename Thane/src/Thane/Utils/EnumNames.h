#pragma once

#include <map>
#include <string>

namespace Thane {
    template<typename T>
    using EnumNames = std::map<T, std::string>;

    template<typename T>
    bool FindByName(const EnumNames<T>& names, const std::string& name, T& found) {
        for (const auto& [value, valueName] : names) {
            if (valueName == name) {
                found = value;
                return true;
            }
        }

        return false;
    }
}
