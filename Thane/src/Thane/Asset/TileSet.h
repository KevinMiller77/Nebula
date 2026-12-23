#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/TextureAsset.h>
#include <Core/Ref.h>
#include <Graphics/Texture.h>
#include <Physics/Collider2D.h>

namespace Thane {
    class TileSet : public Asset {
    public:
        static constexpr const char* TypeName = "TileSet";
        const char* GetTypeName() const override { return TypeName; }

        TileSet() = default;
        TileSet(const std::string& path, uint32_t tileWidth, uint32_t tileHeight);
        TileSet(const Ref<TextureAsset>& texture, uint32_t tileWidth, uint32_t tileHeight);

        void SetMargin(uint32_t pixels);
        uint32_t GetMargin() const { return m_Margin; }

        void SetSpacing(uint32_t pixels);
        uint32_t GetSpacing() const { return m_Spacing; }

        uint32_t GetTileWidth() const { return m_TileWidth; }
        uint32_t GetTileHeight() const { return m_TileHeight; }

        uint32_t GetColumns() const { return GetGrid().Columns; }
        uint32_t GetRows() const { return GetGrid().Rows; }
        uint32_t GetTileCount() const { return (uint32_t)GetGrid().Tiles.size(); }

        uint32_t Index(uint32_t column, uint32_t row) const { return row * GetColumns() + column; }
        const Ref<Texture2D>& GetTile(uint32_t index) const;
        const Ref<Texture2D>& GetTile(uint32_t column, uint32_t row) const { return GetTile(Index(column, row)); }

        void AddCollider(uint32_t tile, const Collider2D& collider);
        void ClearColliders(uint32_t tile);
        const std::vector<Collider2D>& GetColliders(uint32_t tile) const;
        std::vector<uint32_t> GetTilesWithColliders() const;

        void AddTag(uint32_t tile, const std::string& tag);
        void RemoveTag(uint32_t tile, const std::string& tag);
        bool HasTag(uint32_t tile, const std::string& tag) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        struct TileDetails {
            std::set<std::string> Tags;
            std::vector<Collider2D> Colliders;
        };

        struct TileGrid {
            uint32_t Columns = 0, Rows = 0;
            std::vector<Ref<Texture2D>> Tiles;
        };

        const TileGrid& GetGrid() const;

        AssetRef<TextureAsset> m_Texture;

        uint32_t m_TileWidth = 0, m_TileHeight = 0;
        uint32_t m_Margin = 0, m_Spacing = 0;

        std::map<uint32_t, TileDetails> m_Details;

        mutable std::optional<TileGrid> m_Grid;
    };
}
