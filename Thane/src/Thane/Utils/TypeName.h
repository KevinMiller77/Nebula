#pragma once

#include <string>
#include <string_view>

namespace Thane {
    namespace CompilerWords {
        constexpr char ExampleType[]  = "int";

        constexpr char Struct[]       = "struct ";
        constexpr char Class[]        = "class ";
        constexpr char Enum[]         = "enum ";

        constexpr char UnnamedClang[] = "(anonymous namespace)";
        constexpr char UnnamedMSVC[]  = "`anonymous-namespace'";
    }

    template<typename T>
    consteval std::string_view GetTypeText() {
#ifdef _MSC_VER
        return __FUNCSIG__;
#else
        return __PRETTY_FUNCTION__;
#endif
    }

    consteval size_t CountCharsBeforeType() { return GetTypeText<int>().rfind(CompilerWords::ExampleType); }
    consteval size_t CountCharsAfterType() { return GetTypeText<int>().size() - CountCharsBeforeType() - std::string_view(CompilerWords::ExampleType).size(); }

    template<typename T>
    consteval std::string_view GetCompilerTypeName() {
        std::string_view text = GetTypeText<T>();
        text.remove_prefix(CountCharsBeforeType());
        text.remove_suffix(CountCharsAfterType());

        for (std::string_view kind : { CompilerWords::Struct, CompilerWords::Class, CompilerWords::Enum }) {
            if (text.starts_with(kind))
                text.remove_prefix(kind.size());
        }

        return text;
    }

    template<typename T>
    std::string GetTypeName() {
        static_assert(GetCompilerTypeName<T>().find('<') == std::string_view::npos, "Compilers write the name of a template differently. Use a struct of its own instead");

        static_assert(GetCompilerTypeName<T>().find(CompilerWords::UnnamedClang) == std::string_view::npos && GetCompilerTypeName<T>().find(CompilerWords::UnnamedMSVC) == std::string_view::npos,
                      "A type in an unnamed namespace can share its name with another one. Put it in a namespace with a name");

        std::string name(GetCompilerTypeName<T>());
        for (size_t place = name.find("::"); place != std::string::npos; place = name.find("::"))
            name.replace(place, 2, ".");

        return name;
    }
}
