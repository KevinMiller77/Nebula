#pragma once

#include <Thane.h>

#include <string>

namespace FourWilds {
    constexpr char GameName[] = "Four Wilds";
    constexpr float FadeInSeconds = 1.5f;

    constexpr char ProjectFolder[] = FOURWILDS_DIR;
    constexpr char RawFolder[]     = "raw";

    inline std::string RawPath(const std::string& relative) {
        return std::string(ProjectFolder) + "/" + RawFolder + "/" + relative;
    }
}
