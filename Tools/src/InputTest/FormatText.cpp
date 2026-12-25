#include "FormatText.h"

#include <cstdarg>
#include <cstdio>

namespace Thane {
    std::string FormatText(const char* format, ...) {
        char text[512];

        va_list values;
        va_start(values, format);
        std::vsnprintf(text, sizeof(text), format, values);
        va_end(values);

        return text;
    }
}
