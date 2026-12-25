#pragma once

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <Utils/TypeName.h>

#define Fields(...) \
    friend struct ::Thane::FieldAccess; \
    auto GetListedFields() { return std::tie(__VA_ARGS__); } \
    auto GetListedFields() const { return std::tie(__VA_ARGS__); } \
    void ListsFieldsHere() const {} \
    static constexpr std::string_view ListedFieldNames = #__VA_ARGS__

#define Unsaved(...) \
    friend struct ::Thane::FieldAccess; \
    static constexpr std::string_view UnsavedFieldNames = #__VA_ARGS__

namespace Thane {
    struct FieldAccess {
        template<typename T>
        static consteval bool ListsFields() {
            if constexpr (requires { &T::ListsFieldsHere; })
                return std::is_same_v<decltype(&T::ListsFieldsHere), void (T::*)() const>;
            else
                return false;
        }

        struct SameNames { int ListedFieldNames; };

        template<typename T>
        struct WithSameNames : T, SameNames {};

        template<typename T>
        static consteval bool OnlyBaseListsFields() {
            if constexpr (std::is_final_v<T>)
                return false;
            else
                return !ListsFields<T>() && !requires { &WithSameNames<T>::ListedFieldNames; };
        }

        template<typename T>
        static consteval std::string_view GetListedNames() { return T::ListedFieldNames; }

        template<typename T>
        static consteval std::string_view GetUnsavedNames() {
            if constexpr (requires { T::UnsavedFieldNames; })
                return T::UnsavedFieldNames;
            else
                return "";
        }

        template<typename T>
        static auto GetListed(T& object) { return object.GetListedFields(); }
    };

    template<typename T>
    concept HasFields = std::is_class_v<T> && (FieldAccess::ListsFields<T>() || std::is_aggregate_v<T>);

    namespace PlainStruct {
        struct AnyField {
            template<typename T>
            operator T() const;
        };

        template<typename T, typename... Found>
        consteval size_t CountFields() {
            if constexpr (requires { T { Found {}..., AnyField {} }; })
                return CountFields<T, Found..., AnyField>();
            else
                return sizeof...(Found);
        }

        template<typename T>
        constexpr auto TakeApart(T& object) {
            constexpr size_t count = CountFields<std::remove_const_t<T>>();
            static_assert(count <= 24, "A plain struct can have 24 fields. List them with Fields( ... ), or put some in a struct of their own");
            static_assert(count > 0 || std::is_empty_v<T>, "This struct can't be taken apart. List its fields with Fields( ... )");

            if constexpr (count == 0) return std::tie();
            else if constexpr (count == 1) { auto& [a] = object; return std::tie(a); }
            else if constexpr (count == 2) { auto& [a, b] = object; return std::tie(a, b); }
            else if constexpr (count == 3) { auto& [a, b, c] = object; return std::tie(a, b, c); }
            else if constexpr (count == 4) { auto& [a, b, c, d] = object; return std::tie(a, b, c, d); }
            else if constexpr (count == 5) { auto& [a, b, c, d, e] = object; return std::tie(a, b, c, d, e); }
            else if constexpr (count == 6) { auto& [a, b, c, d, e, f] = object; return std::tie(a, b, c, d, e, f); }
            else if constexpr (count == 7) { auto& [a, b, c, d, e, f, g] = object; return std::tie(a, b, c, d, e, f, g); }
            else if constexpr (count == 8) { auto& [a, b, c, d, e, f, g, h] = object; return std::tie(a, b, c, d, e, f, g, h); }
            else if constexpr (count == 9) { auto& [a, b, c, d, e, f, g, h, i] = object; return std::tie(a, b, c, d, e, f, g, h, i); }
            else if constexpr (count == 10) { auto& [a, b, c, d, e, f, g, h, i, j] = object; return std::tie(a, b, c, d, e, f, g, h, i, j); }
            else if constexpr (count == 11) { auto& [a, b, c, d, e, f, g, h, i, j, k] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k); }
            else if constexpr (count == 12) { auto& [a, b, c, d, e, f, g, h, i, j, k, l] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l); }
            else if constexpr (count == 13) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m); }
            else if constexpr (count == 14) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n); }
            else if constexpr (count == 15) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o); }
            else if constexpr (count == 16) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p); }
            else if constexpr (count == 17) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q); }
            else if constexpr (count == 18) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r); }
            else if constexpr (count == 19) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s); }
            else if constexpr (count == 20) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t); }
            else if constexpr (count == 21) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u); }
            else if constexpr (count == 22) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v); }
            else if constexpr (count == 23) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w); }
            else if constexpr (count == 24) { auto& [a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x] = object; return std::tie(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p, q, r, s, t, u, v, w, x); }
        }

        template<typename T>
        union Example {
            constexpr Example() : Nothing() {}
            constexpr ~Example() {}

            char Nothing;
            T Value;
        };

        template<typename T>
        inline Example<T> s_Example;

        template<typename T>
        struct FieldAddress { const T* Address; };

        template<FieldAddress Field>
        consteval std::string_view GetFieldText() {
#ifdef _MSC_VER
            return __FUNCSIG__;
#else
            return __PRETTY_FUNCTION__;
#endif
        }

        template<typename T, size_t Index>
        consteval std::string_view GetFieldName() {
            return FindLastName(GetFieldText<FieldAddress { &std::get<Index>(TakeApart(s_Example<T>.Value)) }>());
        }
    }

    constexpr char PrivateFieldPrefix[] = "m_";

    constexpr std::string_view TakeNextName(std::string_view& names) {
        size_t end = std::min(names.find(','), names.size());
        std::string_view name = names.substr(0, end);
        names.remove_prefix(std::min(end + 1, names.size()));

        size_t start = name.find_first_not_of(' ');
        return name.substr(start, name.find_last_not_of(' ') + 1 - start);
    }

    constexpr bool HasName(std::string_view names, std::string_view name) {
        while (!names.empty()) {
            if (TakeNextName(names) == name)
                return true;
        }

        return false;
    }

    template<HasFields T>
    constexpr auto GetFields(T& object) {
        if constexpr (FieldAccess::ListsFields<std::remove_const_t<T>>())
            return FieldAccess::GetListed(object);
        else
            return PlainStruct::TakeApart(object);
    }

    template<typename T>
    constexpr size_t FieldCount = std::tuple_size_v<decltype(GetFields(std::declval<T&>()))>;

    template<typename T>
    consteval auto FindFieldNames() {
        std::array<std::string_view, FieldCount<T>> names;
        if constexpr (FieldAccess::ListsFields<T>()) {
            std::string_view listed = FieldAccess::GetListedNames<T>();
            for (std::string_view& name : names)
                name = TakeNextName(listed);
        } else {
            [&]<size_t... Index>(std::index_sequence<Index...>) {
                ((names[Index] = PlainStruct::GetFieldName<T, Index>()), ...);
            }(std::make_index_sequence<FieldCount<T>>());
        }

        return names;
    }

    template<typename T>
    consteval bool AreUnsavedFieldsKnown() {
        auto names = FindFieldNames<T>();
        std::string_view unsaved = FieldAccess::GetUnsavedNames<T>();
        while (!unsaved.empty()) {
            if (std::ranges::find(names, TakeNextName(unsaved)) == names.end())
                return false;
        }

        return true;
    }

    constexpr std::string_view GetSavedName(std::string_view field) {
        return field.starts_with(PrivateFieldPrefix) ? field.substr(std::size(PrivateFieldPrefix) - 1) : field;
    }

    template<typename T>
    consteval bool AreSavedNamesDifferent() {
        auto names = FindFieldNames<T>();
        for (std::string_view& name : names)
            name = GetSavedName(name);

        std::ranges::sort(names);
        return std::ranges::adjacent_find(names) == names.end();
    }

    template<HasFields T>
    std::vector<std::string> GetSavedNames() {
        constexpr auto fields = FindFieldNames<T>();

        std::vector<std::string> names;
        for (std::string_view field : fields) {
            if (!HasName(FieldAccess::GetUnsavedNames<T>(), field))
                names.emplace_back(GetSavedName(field));
        }

        return names;
    }

    template<HasFields T, typename Visit>
    void VisitSavedTypes(Visit&& visit) {
        using FieldTypes = decltype(GetFields(std::declval<T&>()));

        [&]<size_t... Index>(std::index_sequence<Index...>) {
            auto visitOne = [&]<size_t Place>() {
                if constexpr (!HasName(FieldAccess::GetUnsavedNames<T>(), FindFieldNames<T>()[Place]))
                    visit.template operator()<std::remove_cvref_t<std::tuple_element_t<Place, FieldTypes>>>();
            };
            (visitOne.template operator()<Index>(), ...);
        }(std::make_index_sequence<FieldCount<T>>());
    }

    template<HasFields T, typename Visit>
    void VisitSavedFields(T& object, Visit&& visit) {
        using Struct = std::remove_const_t<T>;
        static_assert(!FieldAccess::OnlyBaseListsFields<Struct>(), "Only a base of this class lists its fields. List them here with Fields( ... ), with those of the base");
        static_assert(AreSavedNamesDifferent<Struct>(), "Two fields have the same name in a file. m_Gold is Gold there");
        static_assert(AreUnsavedFieldsKnown<Struct>(), "Unsaved( ... ) names a field that the struct doesn't have");

        auto fields = GetFields(object);
        [&]<size_t... Index>(std::index_sequence<Index...>) {
            auto visitOne = [&]<size_t Place>() {
                constexpr std::string_view name = FindFieldNames<Struct>()[Place];
                if constexpr (!HasName(FieldAccess::GetUnsavedNames<Struct>(), name))
                    visit(GetSavedName(name), std::get<Place>(fields));
            };
            (visitOne.template operator()<Index>(), ...);
        }(std::make_index_sequence<FieldCount<Struct>>());
    }
}
