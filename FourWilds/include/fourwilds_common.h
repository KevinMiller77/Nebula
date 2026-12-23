#pragma once

#include <Thane.h>

#include <string>

namespace FourWilds {
    constexpr char GameName[] = "Four Wilds";
    constexpr float FadeInSeconds = 1.5f;

    inline std::string AssetPath(const std::string& relative) {
        return std::string(FOURWILDS_ASSET_DIR) + "/" + relative;
    }
}
