#pragma once

#include <algorithm>
#include <array>
#include <concepts>
#include <exception>
#include <string>
#include <type_traits>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Math/MathYAML.h>
#include <Utils/Fields.h>

namespace Thane {
    template<typename Owner>
    std::type_identity<Owner> GetSaveOwner(void (Owner::*)(YAML::Node&) const);
    template<typename Owner>
    std::type_identity<Owner> GetLoadOwner(void (Owner::*)(const YAML::Node&));

    template<typename T>
    concept HasSave = requires { { GetSaveOwner(&T::Save) } -> std::same_as<std::type_identity<T>>; };
    template<typename T>
    concept HasLoad = requires { { GetLoadOwner(&T::Load) } -> std::same_as<std::type_identity<T>>; };
    template<typename T>
    concept HasOwnSave = HasSave<T> && HasLoad<T>;

    struct SameSaveName { int Save; };
    struct SameLoadName { int Load; };

    template<typename T, typename SameName>
    struct WithSameName : T, SameName {};

    template<typename T>
    consteval bool HasBrokenSave() {
        if constexpr (HasOwnSave<T> || std::is_final_v<T>)
            return false;
        else
            return HasSave<T> || HasLoad<T> || (!requires { &WithSameName<T, SameSaveName>::Save; } && !requires { &WithSameName<T, SameLoadName>::Load; });
    }

    template<typename T>
    concept HasConverter = requires(const T& value, T& loaded, const YAML::Node& data) {
        { YAML::convert<T>::encode(value) } -> std::convertible_to<YAML::Node>;
        { YAML::convert<T>::decode(data, loaded) } -> std::convertible_to<bool>;
    };

    template<typename T>
    concept IsMapType = requires { typename T::key_type; typename T::mapped_type; };

    template<typename T>
    concept IsListType = !std::is_same_v<T, std::string> && requires(T& list, typename T::value_type item) { list.push_back(item); };

    template<typename T>
    constexpr bool IsPairType = false;
    template<typename First, typename Second>
    constexpr bool IsPairType<std::pair<First, Second>> = true;

    template<typename T>
    constexpr bool IsArrayType = false;
    template<typename T, size_t Size>
    constexpr bool IsArrayType<std::array<T, Size>> = true;

    template<typename T>
    constexpr bool IsByteNumber = std::integral<T> && !std::is_same_v<T, bool> && sizeof(T) == 1;

    template<typename T>
    constexpr bool AlwaysFalse = false;

    template<typename T>
    YAML::Node SaveValue(const T& value) {
        YAML::Node saved;
        if constexpr (HasOwnSave<T>) {
            value.Save(saved);
        } else if constexpr (IsMapType<T>) {
            saved = YAML::Node(YAML::NodeType::Map);
            for (const auto& [key, item] : value)
                saved[SaveValue(key)] = SaveValue(item);
        } else if constexpr (IsListType<T> || IsArrayType<T>) {
            saved = YAML::Node(YAML::NodeType::Sequence);
            for (const auto& item : value)
                saved.push_back(SaveValue<typename T::value_type>(item));
        } else if constexpr (IsPairType<T>) {
            saved.push_back(SaveValue(value.first));
            saved.push_back(SaveValue(value.second));
        } else if constexpr (IsByteNumber<T>) {
            saved = (int)value;
        } else if constexpr (std::floating_point<T>) {
            saved = TinyToZero(value);
        } else if constexpr (HasConverter<T>) {
            saved = YAML::convert<T>::encode(value);
        } else if constexpr (HasFields<T>) {
            static_assert(!HasBrokenSave<T>(), "Save and Load of this type don't fit. They are void Save(YAML::Node& data) const and void Load(const YAML::Node& data), both public and in the type itself");

            saved = YAML::Node(YAML::NodeType::Map);
            VisitSavedFields(value, [&](std::string_view name, const auto& field) { saved[std::string(name)] = SaveValue(field); });
        } else {
            static_assert(AlwaysFalse<T>, "This type can't be saved. Name its fields with Fields( ... ), leave it out with Unsaved( ... ), or give it Save and Load");
        }

        return saved;
    }

    template<typename T>
    void LoadValue(const YAML::Node& saved, T& value) {
        if constexpr (HasOwnSave<T>) {
            try {
                value.Load(saved);
            } catch (const YAML::Exception&) {
                throw;
            } catch (const std::exception& error) {
                throw YAML::Exception(saved.Mark(), error.what());
            }
        } else if constexpr (IsMapType<T>) {
            if (!saved.IsMap())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value.clear();
            for (const auto& entry : saved) {
                typename T::key_type key {};
                LoadValue(entry.first, key);
                LoadValue(entry.second, value[key]);
            }
        } else if constexpr (IsListType<T>) {
            if (!saved.IsSequence())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value.clear();
            for (const YAML::Node& entry : saved) {
                typename T::value_type item {};
                LoadValue(entry, item);
                value.push_back(std::move(item));
            }
        } else if constexpr (IsArrayType<T>) {
            if (!saved.IsSequence())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            for (size_t i = 0; i < std::min(value.size(), saved.size()); i++)
                LoadValue(saved[i], value[i]);
        } else if constexpr (IsPairType<T>) {
            if (!saved.IsSequence() || saved.size() != 2)
                throw YAML::TypedBadConversion<T>(saved.Mark());

            LoadValue(saved[0], value.first);
            LoadValue(saved[1], value.second);
        } else if constexpr (IsByteNumber<T>) {
            int number = 0;
            LoadValue(saved, number);
            if (!std::in_range<std::conditional_t<std::is_signed_v<T>, int8_t, uint8_t>>(number))
                throw YAML::TypedBadConversion<T>(saved.Mark());

            value = (T)number;
        } else if constexpr (HasConverter<T>) {
            if (!YAML::convert<T>::decode(saved, value))
                throw YAML::TypedBadConversion<T>(saved.Mark());
        } else if constexpr (HasFields<T>) {
            if (!saved.IsMap())
                throw YAML::TypedBadConversion<T>(saved.Mark());

            VisitSavedFields(value, [&](std::string_view name, auto& field) {
                const YAML::Node data = saved[std::string(name)];
                if (!data)
                    return;

                try {
                    LoadValue(data, field);
                } catch (const YAML::Exception& error) {
                    throw YAML::Exception(error.mark, std::string(name) + ": " + error.msg);
                }
            });
        } else {
            static_assert(AlwaysFalse<T>, "This type can't be loaded. Name its fields with Fields( ... ), leave it out with Unsaved( ... ), or give it Save and Load");
        }
    }
}
