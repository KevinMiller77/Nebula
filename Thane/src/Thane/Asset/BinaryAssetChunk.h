#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    // Raw bytes that belong to an asset, such as its pixels
    struct BinaryAssetChunk {
        std::string Name;
        std::vector<uint8_t> Data;
    };
}
