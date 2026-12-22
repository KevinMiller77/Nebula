#pragma once

#include <Nebula.h>

#include <string>

namespace CotF {
    inline std::string AssetPath(const std::string& relative) {
        return std::string(COTF_ASSET_DIR) + "/" + relative;
    }
}
