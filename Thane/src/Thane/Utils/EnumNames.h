#pragma once

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#define THN_NAME(type, name) { type::name, #name }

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

    constexpr int FirstSearchedEnumValue = -128;
    constexpr int SearchedEnumValues = 384;

    std::vector<std::string> SplitEnumValues(std::string_view text);

    template<typename T, int Number>
    concept CanHoldNumber = requires { typename std::integral_constant<T, static_cast<T>(Number)>; };

    template<typename T, int Number>
    consteval T MakeEnumValue() {
        if constexpr (!std::is_convertible_v<T, int> || CanHoldNumber<T, Number>)
            return static_cast<T>(Number);
        else
            return T();
    }

    template<auto... Values>
    constexpr const char* GetEnumValuesText() {
#ifdef _MSC_VER
        return __FUNCSIG__;
#else
        return __PRETTY_FUNCTION__;
#endif
    }

    template<typename T>
    EnumNames<T> FindEnumNames() {
        return []<int... Index>(std::integer_sequence<int, Index...>) {
            const std::array values = { MakeEnumValue<T, FirstSearchedEnumValue + Index>()... };
            const std::vector<std::string> found = SplitEnumValues(GetEnumValuesText<MakeEnumValue<T, FirstSearchedEnumValue + Index>()...>());

            EnumNames<T> names;
            for (size_t i = 0; i < std::min(found.size(), values.size()); i++) {
                if (!found[i].empty())
                    names.emplace(values[i], found[i]);
            }

            return names;
        }(std::make_integer_sequence<int, SearchedEnumValues>());
    }

    template<typename T>
    EnumNames<T>& GetChangeableEnumNames() {
        static EnumNames<T> s_Names = FindEnumNames<T>();
        return s_Names;
    }

    template<typename T>
    const EnumNames<T>& GetEnumNames() { return GetChangeableEnumNames<T>(); }

    template<typename T>
    void ListEnumNames(const EnumNames<T>& names) {
        for (const auto& [value, name] : names)
            GetChangeableEnumNames<T>()[value] = name;
    }
}
