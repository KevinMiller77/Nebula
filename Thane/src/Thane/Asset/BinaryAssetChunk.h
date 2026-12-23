#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    struct BinaryAssetChunk {
        std::string Name;
        std::vector<uint8_t> Data;
    };
}
