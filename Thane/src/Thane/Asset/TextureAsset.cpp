#include "TextureAsset.h"

#include <Graphics/Image.h>
#include <Utils/FileIO.h>

namespace Thane {
    static constexpr char s_PictureChunk[] = "Picture";

    bool TextureAsset::Import(const std::filesystem::path& picture) {
        std::vector<uint8_t> file;
        if (!LoadFile(picture, file) || !Image::Decode(file).Loaded)
            return false;

        m_Picture = std::move(file);
        m_Texture = nullptr;
        MarkDirty();

        return true;
    }

    const Ref<Texture2D>& TextureAsset::GetTexture() {
        if (!m_Texture)
            m_Texture = Texture2D::Create(Image::Decode(m_Picture));

        return m_Texture;
    }

    void TextureAsset::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        chunks.push_back({ s_PictureChunk, m_Picture });
    }

    bool TextureAsset::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (BinaryAssetChunk& chunk : chunks) {
            if (chunk.Name == s_PictureChunk)
                m_Picture = std::move(chunk.Data);
        }

        return !m_Picture.empty();
    }
}
