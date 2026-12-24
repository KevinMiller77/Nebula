#include "Image.h"

#include <algorithm>

#include <stb_image.h>

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr int s_Channels = 4;

    Image Image::Load(const std::string& path) {
        std::vector<uint8_t> file;
        LoadFile(std::filesystem::u8path(path), file);

        Image image = Decode(file);
        if (!image.Loaded)
            LOG_ERR("[Image] Couldn't load %s\n", path.c_str());

        return image;
    }

    Image Image::Decode(const std::vector<uint8_t>& file) {
        int width = 0, height = 0, channelsInFile = 0;
        stbi_set_flip_vertically_on_load(1);
        stbi_uc* data = stbi_load_from_memory(file.data(), (int)file.size(), &width, &height, &channelsInFile, s_Channels);

        if (!data) {
            LOG_ERR("[Image] Not a picture: %s\n", stbi_failure_reason());
            return { 1, 1, { 255, 0, 255, 255 }, false };
        }

        Image image { (uint32_t)width, (uint32_t)height, {}, true };
        image.Pixels.assign(data, data + (size_t)width * height * s_Channels);
        stbi_image_free(data);

        return image;
    }

    // Each pixel is the average of four. Transparent ones only count when all four are, or edges would get a rim in their color.
    Image Image::ShrinkToHalf() const {
        Image half { std::max(Width / 2, 1u), std::max(Height / 2, 1u), {}, Loaded };
        half.Pixels.reserve((size_t)half.Width * half.Height * s_Channels);

        for (uint32_t y = 0; y < half.Height; y++) {
            for (uint32_t x = 0; x < half.Width; x++) {
                uint32_t visibleColor[3] = {};
                uint32_t plainColor[3] = {};
                uint32_t alpha = 0;

                for (uint32_t corner = 0; corner < 4; corner++) {
                    uint32_t column = std::min(x * 2 + corner % 2, Width - 1);
                    uint32_t row = std::min(y * 2 + corner / 2, Height - 1);
                    const uint8_t* pixel = &Pixels[((size_t)row * Width + column) * s_Channels];

                    for (int channel = 0; channel < 3; channel++) {
                        visibleColor[channel] += pixel[channel] * pixel[3];
                        plainColor[channel] += pixel[channel];
                    }
                    alpha += pixel[3];
                }

                for (int channel = 0; channel < 3; channel++)
                    half.Pixels.push_back((uint8_t)(alpha > 0 ? (visibleColor[channel] + alpha / 2) / alpha : (plainColor[channel] + 2) / 4));
                half.Pixels.push_back((uint8_t)((alpha + 2) / 4));
            }
        }

        return half;
    }
}
