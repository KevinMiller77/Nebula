#include "TextureAsset.h"

#include <Graphics/Image.h>
#include <Utils/FileIO.h>

namespace Thane {
    static constexpr char s_PictureChunk[] = "Picture";

    bool TextureAsset::Import(const std::filesystem::path& picture) {
        std::string file;
        if (!LoadFile(picture, file))
            return false;

        std::vector<uint8_t> bytes(file.begin(), file.end());
        if (!Image::Decode(bytes).Loaded)
            return false;

        m_Picture = std::move(bytes);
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
