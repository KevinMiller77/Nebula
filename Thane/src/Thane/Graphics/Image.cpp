#include "Image.h"

#include <stb_image.h>

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    Image Image::Load(const std::string& path) {
        std::string file;
        LoadFile(std::filesystem::u8path(path), file);

        Image image = Decode({ file.begin(), file.end() });
        if (!image.Loaded)
            LOG_ERR("[Image] Couldn't load %s\n", path.c_str());

        return image;
    }

    Image Image::Decode(const std::vector<uint8_t>& file) {
        constexpr int Channels = 4;

        int width = 0, height = 0, channelsInFile = 0;
        stbi_set_flip_vertically_on_load(1);
        stbi_uc* data = stbi_load_from_memory(file.data(), (int)file.size(), &width, &height, &channelsInFile, Channels);

        if (!data) {
            LOG_ERR("[Image] Not a picture: %s\n", stbi_failure_reason());
            return { 1, 1, { 255, 0, 255, 255 }, false };
        }

        Image image { (uint32_t)width, (uint32_t)height, {}, true };
        image.Pixels.assign(data, data + (size_t)width * height * Channels);
        stbi_image_free(data);

        return image;
    }
}
