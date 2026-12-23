#include "TextureCubeAsset.h"

#include <Graphics/Image.h>

namespace Thane {
    const Ref<TextureCube>& TextureCubeAsset::GetTexture() {
        if (!m_Texture)
            m_Texture = TextureCube::Create(Image::Decode(GetFile()));

        return m_Texture;
    }

    bool TextureCubeAsset::CanUse(const std::vector<uint8_t>& file) const {
        Image image = Image::Decode(file);

        return image.Loaded && TextureCube::IsCross(image);
    }
}
