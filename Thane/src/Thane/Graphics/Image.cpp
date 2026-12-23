#include "Image.h"

#include <stb_image.h>

#include <Utils/Logging.h>

namespace Thane {
    Image Image::Load(const std::string& path) {
        constexpr int Channels = 4;

        int width = 0, height = 0, channelsInFile = 0;
        stbi_set_flip_vertically_on_load(1);
        stbi_uc* data = stbi_load(path.c_str(), &width, &height, &channelsInFile, Channels);

        if (!data) {
            LOG_ERR("[Image] Couldn't load %s: %s\n", path.c_str(), stbi_failure_reason());
            return { 1, 1, { 255, 0, 255, 255 }, false };
        }

        Image image { (uint32_t)width, (uint32_t)height, {}, true };
        image.Pixels.assign(data, data + (size_t)width * height * Channels);
        stbi_image_free(data);

        return image;
    }
}
