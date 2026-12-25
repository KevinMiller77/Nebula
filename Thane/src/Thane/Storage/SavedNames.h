#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <Storage/FieldsYAML.h>
#include <Storage/Renames.h>
#include <Utils/EnumNames.h>
#include <Utils/Fields.h>
#include <Utils/TypeName.h>

namespace Thane {
    class SavedNames {
    public:
        static constexpr char FileName[] = "SavedNames.yaml";

        template<typename T>
        static void Add() {
            if constexpr (HasOwnSave<T> || (HasConverter<T> && !IsMapType<T> && !IsListType<T> && !IsArrayType<T> && !IsPairType<T>)) {
                return;
            } else if constexpr (IsMapType<T>) {
                Add<typename T::key_type>();
                Add<typename T::mapped_type>();
            } else if constexpr (IsListType<T> || IsArrayType<T>) {
                Add<typename T::value_type>();
            } else if constexpr (IsPairType<T>) {
                Add<typename T::first_type>();
                Add<typename T::second_type>();
            } else if constexpr (std::is_enum_v<T>) {
                AddType<T>({ &GetValueNames<T>, &IsRenamedValue<T>, true });
            } else if constexpr (HasFields<T> && !std::is_empty_v<T>) {
                if (AddType<T>({ &GetSavedNames<T>, &IsRenamedField<T>, false }))
                    VisitSavedTypes<T>([]<typename Field>() { Add<Field>(); });
            }
        }

        static void UpdateFile(const std::filesystem::path& file);

    private:
        struct NamedType {
            std::vector<std::string> (*GetNames)() = nullptr;
            bool (*IsRenamed)(const std::string& name) = nullptr;
            bool IsEnum = false;
        };

        template<typename T>
        static bool AddType(const NamedType& type) {
            static bool s_IsAdded = false;
            if (std::exchange(s_IsAdded, true))
                return false;

            if constexpr (IsNameSameEverywhere<T>())
                s_NewTypes[GetTypeName<T>()] = type;

            return true;
        }

        template<typename T>
        static std::vector<std::string> GetValueNames() {
            std::vector<std::string> names;
            for (const auto& [value, name] : GetEnumNames<T>())
                names.push_back(name);

            return names;
        }

        template<typename T>
        static bool IsRenamedValue(const std::string& name) { return s_RenamedValues<T>.count(name) > 0; }
        template<typename T>
        static bool IsRenamedField(const std::string& name) { return s_RenamedFields<T>.count(name) > 0; }

        static bool AddNewNames(const std::string& typeName, const NamedType& type, std::vector<std::string>& known);

        static std::map<std::string, NamedType> s_NewTypes;
    };
}
