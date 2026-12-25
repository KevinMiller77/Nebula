#include "EnumNames.h"

#include <Utils/TypeName.h>

namespace Thane {
    static std::string FindValueName(std::string_view value) {
        std::string_view name = FindLastName(value);
        bool isNumber = name.front() >= '0' && name.front() <= '9';
        return isNumber ? "" : std::string(name);
    }

    // Clang writes [Values = <Shop::Open, (Shop::LockState)1>], MSVC writes GetEnumValuesText<Shop::Open,(enum Shop::LockState)0x1>(void)
    std::vector<std::string> SplitEnumValues(std::string_view text) {
        size_t start = text.find('<') + 1;
        size_t end = text.rfind('>');

        std::vector<std::string> names;
        int depth = 0;
        for (size_t i = start; i <= end; i++) {
            if (i == end || (text[i] == ',' && depth == 0)) {
                names.push_back(FindValueName(text.substr(start, i - start)));
                start = i + 1;
            }

            depth += text[i] == '<' || text[i] == '(';
            depth -= text[i] == '>' || text[i] == ')';
        }

        return names;
    }
}
