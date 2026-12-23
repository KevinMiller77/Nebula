#include "FontAsset.h"

#include <Utils/FileIO.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_FontChunk[] = "Font";

    bool FontAsset::Import(const std::filesystem::path& font) {
        std::vector<uint8_t> file;
        if (!LoadFile(font, file))
            return false;

        if (!Font::IsFont(file)) {
            LOG_ERR("[Asset] %s isn't a ttf or otf font\n", font.u8string().c_str());
            return false;
        }

        m_File = std::move(file);
        m_Font = nullptr;
        MarkDirty();

        return true;
    }

    const Ref<Font>& FontAsset::GetFont() {
        if (!m_Font)
            m_Font = Font::Create(m_File);
        if (!m_Font)
            m_Font = Font::GetDefault();

        return m_Font;
    }

    void FontAsset::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const {
        chunks.push_back({ s_FontChunk, m_File });
    }

    bool FontAsset::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) {
        for (BinaryAssetChunk& chunk : chunks) {
            if (chunk.Name == s_FontChunk)
                m_File = std::move(chunk.Data);
        }

        return !m_File.empty();
    }
}
