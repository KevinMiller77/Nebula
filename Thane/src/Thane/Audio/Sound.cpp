#include "Sound.h"

#include <miniaudio.h>

namespace Thane {
    bool Sound::CanUse(const std::vector<uint8_t>& file) const {
        ma_decoder decoder;
        if (ma_decoder_init_memory(file.data(), file.size(), nullptr, &decoder) != MA_SUCCESS)
            return false;

        ma_decoder_uninit(&decoder);

        return true;
    }
}
