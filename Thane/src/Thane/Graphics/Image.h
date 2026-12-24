#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Thane {
    struct Image {
        uint32_t Width = 0;
        uint32_t Height = 0;
        std::vector<uint8_t> Pixels;

        bool Loaded = false;

        static Image Load(const std::string& path);
        static Image Decode(const std::vector<uint8_t>& file);

        Image ShrinkToHalf() const;
    };
}
