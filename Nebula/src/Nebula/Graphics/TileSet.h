#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Nebula {
    class TileSet {
    public:
        TileSet(const std::string& path, uint32_t tileWidth, uint32_t tileHeight);
        TileSet(const Ref<Texture2D>& texture, uint32_t tileWidth, uint32_t tileHeight);

        const Ref<Texture2D>& GetTexture() const { return m_Texture; }

        uint32_t GetTileWidth() const { return m_TileWidth; }
        uint32_t GetTileHeight() const { return m_TileHeight; }

        uint32_t GetColumns() const { return m_Columns; }
        uint32_t GetRows() const { return m_Rows; }
        uint32_t GetTileCount() const { return (uint32_t)m_Tiles.size(); }

        uint32_t Index(uint32_t column, uint32_t row) const { return row * m_Columns + column; }
        const Ref<Texture2D>& GetTile(uint32_t index) const;
        const Ref<Texture2D>& GetTile(uint32_t column, uint32_t row) const { return GetTile(Index(column, row)); }

    private:
        void Slice();

        Ref<Texture2D> m_Texture;
        std::vector<Ref<Texture2D>> m_Tiles;

        uint32_t m_TileWidth, m_TileHeight;
        uint32_t m_Columns = 0, m_Rows = 0;
    };
}
