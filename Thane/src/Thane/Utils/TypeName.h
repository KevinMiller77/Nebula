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

    constexpr bool IsNameLetter(char letter) {
        return (letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || letter == '_' || (unsigned char)letter >= 0x80;
    }

    constexpr std::string_view FindLastName(std::string_view text) {
        if (size_t arguments = text.rfind(">("); arguments != std::string_view::npos)
            text = text.substr(0, arguments);

        size_t end = text.size();
        while (!IsNameLetter(text[end - 1]))
            end--;

        size_t start = end;
        while (IsNameLetter(text[start - 1]))
            start--;

        return text.substr(start, end - start);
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
    constexpr bool IsNameSameEverywhere() {
        std::string_view name = GetCompilerTypeName<T>();
        for (std::string_view part : { "<", CompilerWords::UnnamedClang, CompilerWords::UnnamedMSVC }) {
            if (name.find(part) != std::string_view::npos)
                return false;
        }

        return true;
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
