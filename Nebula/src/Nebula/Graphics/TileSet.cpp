#include "TileSet.h"

#include <Utils/Logging.h>

namespace Nebula {
    TileSet::TileSet(const std::string& path, uint32_t tileWidth, uint32_t tileHeight)
        : m_Texture(Texture2D::Create(path)), m_TileWidth(tileWidth), m_TileHeight(tileHeight) {
        Slice();
    }

    TileSet::TileSet(const Ref<Texture2D>& texture, uint32_t tileWidth, uint32_t tileHeight)
        : m_Texture(texture), m_TileWidth(tileWidth), m_TileHeight(tileHeight) {
        Slice();
    }

    void TileSet::Slice() {
        if (!m_Texture || m_TileWidth == 0 || m_TileHeight == 0) {
            LOG_ERR("[TileSet] Invalid texture or tile size\n");
            return;
        }

        m_Columns = m_Texture->GetWidth() / m_TileWidth;
        m_Rows = m_Texture->GetHeight() / m_TileHeight;
        m_Tiles.reserve(m_Columns * m_Rows);

        // Textures are flipped on load, so image row 0 is the last row in texture space
        for (uint32_t row = 0; row < m_Rows; row++) {
            uint32_t y = m_Texture->GetHeight() - (row + 1) * m_TileHeight;
            for (uint32_t column = 0; column < m_Columns; column++)
                m_Tiles.push_back(m_Texture->GetSubTexture(column * m_TileWidth, y, m_TileWidth, m_TileHeight));
        }
    }

    const Ref<Texture2D>& TileSet::GetTile(uint32_t index) const {
        static Ref<Texture2D> s_None = nullptr;
        if (index >= m_Tiles.size()) {
            LOG_ERR("[TileSet] Tile %u is out of range (%zu tiles)\n", index, m_Tiles.size());
            return s_None;
        }

        return m_Tiles[index];
    }
}
