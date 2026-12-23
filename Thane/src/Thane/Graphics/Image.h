#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    // Pixels are RGBA, bottom row first
    struct Image {
        uint32_t Width = 0;
        uint32_t Height = 0;
        std::vector<uint8_t> Pixels;

        // False when the file couldn't be read. The image is then a single magenta pixel
        bool Loaded = false;

        static Image Load(const std::string& path);
    };
}
