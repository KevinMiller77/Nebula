#include "TileMap.h"

#include <sstream>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/TextYAML.h>
#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr int s_MaxSide = 16384;
    static constexpr char s_DefaultLayerName[] = "Layer";

    StrKey( TileSet   );
    StrKey( Size      );
    StrKey( TileSize  );

    StrKey( Layers    );
    StrKey( Name      );
    StrKey( Tint      );
    StrKey( Visible   );
    StrKey( SortLayer );
    StrKey( Rows      );

    TileMap::TileMap(const Ref<TileSet>& tiles, uint32_t width, uint32_t height, float tileSize)
        : m_TileSet(tiles), m_Width(width), m_Height(height), m_TileSize(tileSize) {}

    void TileMap::AddLayer(const std::string& name, int32_t fill) {
        m_Layers.push_back({ GetUniqueName(name, s_DefaultLayerName, m_Layers), std::vector<int32_t>((size_t)m_Width * m_Height, fill) });
        MarkDirty();
    }

    void TileMap::SetLayerTint(uint32_t layer, const Vec4f& tint) {
        m_Layers[layer].Tint = tint;
        MarkDirty();
    }

    void TileMap::SetLayerVisible(uint32_t layer, bool visible) {
        m_Layers[layer].Visible = visible;
        MarkDirty();
    }

    void TileMap::SetLayerSortLayer(uint32_t layer, int sortLayer) {
        m_Layers[layer].SortLayer = sortLayer;
        MarkDirty();
    }

    bool TileMap::Contains(uint32_t layer, uint32_t x, uint32_t y) const {
        return layer < m_Layers.size() && x < m_Width && y < m_Height;
    }

    void TileMap::SetTile(uint32_t layer, uint32_t x, uint32_t y, int32_t tile) {
        if (!Contains(layer, x, y))
            return;

        m_Layers[layer].Tiles[(size_t)y * m_Width + x] = tile;
        MarkDirty();
    }

    void TileMap::Fill(uint32_t layer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, int32_t tile) {
        for (uint32_t row = y; row < y + height; row++) {
            for (uint32_t column = x; column < x + width; column++)
                SetTile(layer, column, row, tile);
        }
    }

    int32_t TileMap::GetTile(uint32_t layer, uint32_t x, uint32_t y) const {
        return Contains(layer, x, y) ? m_Layers[layer].Tiles[(size_t)y * m_Width + x] : Empty;
    }

    Vec2f TileMap::GetPixelFromCorner(uint32_t x, uint32_t y, const Vec2f& pixel) const {
        const TileSet& tiles = *GetTileSet();
        float right = (float)x + pixel.X / (float)tiles.GetTileWidth();
        float up = pixel.Y / (float)tiles.GetTileHeight() - (float)(y + 1);

        return { right * m_TileSize, up * m_TileSize };
    }

    void TileMap::Serialize(YAML::Node& data) const {
        data[StrKey::TileSet] = m_TileSet;
        data[StrKey::Size] = Vec2i((int)m_Width, (int)m_Height);
        data[StrKey::TileSize] = m_TileSize;

        for (const TileMapLayer& layer : m_Layers) {
            YAML::Node saved;
            saved[StrKey::Name] = layer.Name;
            saved[StrKey::Tint] = layer.Tint;
            saved[StrKey::Visible] = layer.Visible;
            saved[StrKey::SortLayer] = layer.SortLayer;

            for (uint32_t y = 0; y < m_Height; y++) {
                std::ostringstream row;
                for (uint32_t x = 0; x < m_Width; x++)
                    row << (x == 0 ? "" : " ") << layer.Tiles[(size_t)y * m_Width + x];

                saved[StrKey::Rows].push_back(row.str());
            }

            data[StrKey::Layers].push_back(saved);
        }
    }

    bool TileMap::Deserialize(const YAML::Node& data, uint32_t version) {
        Vec2i size = data[StrKey::Size].as<Vec2i>();
        m_TileSize = data[StrKey::TileSize].as<float>(1.0f);
        if (size.X <= 0 || size.Y <= 0 || size.X > s_MaxSide || size.Y > s_MaxSide || m_TileSize <= 0.0f)
            return false;

        m_Width = (uint32_t)size.X;
        m_Height = (uint32_t)size.Y;

        for (const YAML::Node& saved : data[StrKey::Layers]) {
            TileMapLayer layer;
            layer.Name = GetUniqueName(ReadText(saved[StrKey::Name]), s_DefaultLayerName, m_Layers);
            layer.Tint = saved[StrKey::Tint].as<Vec4f>(layer.Tint);
            layer.Visible = saved[StrKey::Visible].as<bool>(true);
            layer.SortLayer = saved[StrKey::SortLayer].as<int>(0);

            if (saved[StrKey::Rows].size() != m_Height)
                return false;

            layer.Tiles.reserve((size_t)m_Width * m_Height);
            for (const YAML::Node& savedRow : saved[StrKey::Rows]) {
                std::istringstream row(savedRow.as<std::string>());
                size_t rowEnd = layer.Tiles.size() + m_Width;

                for (int32_t tile; row >> tile;)
                    layer.Tiles.push_back(tile);

                if (!row.eof() || layer.Tiles.size() != rowEnd)
                    return false;
            }

            m_Layers.push_back(std::move(layer));
        }

        m_TileSet = data[StrKey::TileSet].as<AssetRef<TileSet>>();

        return true;
    }
}
