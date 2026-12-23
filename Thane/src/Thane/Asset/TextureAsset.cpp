#include "TextureAsset.h"

#include <Graphics/Image.h>

namespace Thane {
    const Ref<Texture2D>& TextureAsset::GetTexture() {
        if (!m_Texture)
            m_Texture = Texture2D::Create(Image::Decode(GetFile()));

        return m_Texture;
    }

    bool TextureAsset::CanUse(const std::vector<uint8_t>& file) const {
        return Image::Decode(file).Loaded;
    }
}
