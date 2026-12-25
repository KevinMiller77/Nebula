#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/TileSet.h>
#include <Core/Ref.h>
#include <Math/AABB2D.h>
#include <Math/Math.h>

namespace Thane {
    struct TileMapLayer {
        std::string Name;

        std::vector<int32_t> Tiles;

        Vec4f Tint { 1.0f, 1.0f, 1.0f, 1.0f };
        bool Visible = true;

        int SortLayer = 0;
    };

    // Row 0 is the top row
    class TileMap : public Asset {
    public:
        static constexpr const char* TypeName = "TileMap";
        const char* GetTypeName() const override { return TypeName; }

        static constexpr int32_t Empty = -1;

        TileMap() = default;
        TileMap(const Ref<TileSet>& tiles, uint32_t width, uint32_t height, float tileSize = 1.0f);

        const Ref<TileSet>& GetTileSet() const { return m_TileSet.Get(); }

        uint32_t GetWidth() const { return m_Width; }
        uint32_t GetHeight() const { return m_Height; }
        float GetTileSize() const { return m_TileSize; }
        AABB2D GetBounds() const { return { { 0.0f, (float)m_Height * -m_TileSize }, { (float)m_Width * m_TileSize, 0.0f } }; }

        void AddLayer(const std::string& name, int32_t fill = Empty);
        void SetLayerTint(uint32_t layer, const Vec4f& tint);
        void SetLayerVisible(uint32_t layer, bool visible);
        void SetLayerSortLayer(uint32_t layer, int sortLayer);
        const std::vector<TileMapLayer>& GetLayers() const { return m_Layers; }

        void SetTile(uint32_t layer, uint32_t x, uint32_t y, int32_t tile);
        void Fill(uint32_t layer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, int32_t tile);
        int32_t GetTile(uint32_t layer, uint32_t x, uint32_t y) const;

        Vec2f GetPixelFromCorner(uint32_t x, uint32_t y, const Vec2f& pixel) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        bool Contains(uint32_t layer, uint32_t x, uint32_t y) const;

        AssetRef<TileSet> m_TileSet;

        uint32_t m_Width = 0, m_Height = 0;
        float m_TileSize = 1.0f;

        std::vector<TileMapLayer> m_Layers;
    };
}
