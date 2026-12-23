#include "TileSet.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Math/MathYAML.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace TileSetKeys {
        constexpr char Texture[]   = "Texture";
        constexpr char TileSize[]  = "TileSize";
        constexpr char Margin[]    = "Margin";
        constexpr char Spacing[]   = "Spacing";
        constexpr char Tiles[]     = "Tiles";
        constexpr char Tile[]      = "Tile";
        constexpr char Tags[]      = "Tags";
        constexpr char Colliders[] = "Colliders";
    }

    static Ref<TextureAsset> ImportTexture(const std::string& path) {
        Ref<TextureAsset> texture = CreateRef<TextureAsset>();
        texture->Import(path);

        return texture;
    }

    static uint32_t CountTiles(uint32_t textureSize, uint32_t tileSize, uint32_t margin, uint32_t spacing) {
        return textureSize > margin ? (textureSize - margin + spacing) / (tileSize + spacing) : 0;
    }

    TileSet::TileSet(const std::string& path, uint32_t tileWidth, uint32_t tileHeight)
        : TileSet(ImportTexture(path), tileWidth, tileHeight) {}

    TileSet::TileSet(const Ref<TextureAsset>& texture, uint32_t tileWidth, uint32_t tileHeight)
        : m_Texture(texture), m_TileWidth(tileWidth), m_TileHeight(tileHeight) {}

    void TileSet::SetMargin(uint32_t pixels) {
        m_Margin = pixels;
        m_Grid.reset();
        MarkDirty();
    }

    void TileSet::SetSpacing(uint32_t pixels) {
        m_Spacing = pixels;
        m_Grid.reset();
        MarkDirty();
    }

    const TileSet::TileGrid& TileSet::GetGrid() const {
        if (m_Grid)
            return *m_Grid;

        m_Grid.emplace();

        if (!m_Texture.Get() || m_TileWidth == 0 || m_TileHeight == 0) {
            LOG_ERR("[TileSet] Invalid texture or tile size\n");
            return *m_Grid;
        }

        const Ref<Texture2D>& texture = m_Texture.Get()->GetTexture();
        m_Grid->Columns = CountTiles(texture->GetWidth(), m_TileWidth, m_Margin, m_Spacing);
        m_Grid->Rows = CountTiles(texture->GetHeight(), m_TileHeight, m_Margin, m_Spacing);
        m_Grid->Tiles.reserve(m_Grid->Columns * m_Grid->Rows);

        for (uint32_t row = 0; row < m_Grid->Rows; row++) {
            uint32_t top = texture->GetHeight() - m_Margin - row * (m_TileHeight + m_Spacing);
            uint32_t bottom = top - m_TileHeight;

            for (uint32_t column = 0; column < m_Grid->Columns; column++) {
                uint32_t left = m_Margin + column * (m_TileWidth + m_Spacing);
                m_Grid->Tiles.push_back(texture->GetSubTexture(left, bottom, m_TileWidth, m_TileHeight));
            }
        }

        return *m_Grid;
    }

    const Ref<Texture2D>& TileSet::GetTile(uint32_t index) const {
        static const Ref<Texture2D> s_None = nullptr;
        const std::vector<Ref<Texture2D>>& tiles = GetGrid().Tiles;
        if (index >= tiles.size()) {
            LOG_ERR("[TileSet] Tile %u is out of range (%zu tiles)\n", index, tiles.size());
            return s_None;
        }

        return tiles[index];
    }

    void TileSet::AddCollider(uint32_t tile, const Collider2D& collider) {
        Collider2D::AddTo(m_Details[tile].Colliders, collider);
        MarkDirty();
    }

    void TileSet::ClearColliders(uint32_t tile) {
        m_Details[tile].Colliders.clear();
        MarkDirty();
    }

    const std::vector<Collider2D>& TileSet::GetColliders(uint32_t tile) const {
        static const std::vector<Collider2D> s_None;
        auto details = m_Details.find(tile);

        return details != m_Details.end() ? details->second.Colliders : s_None;
    }

    std::vector<uint32_t> TileSet::GetTilesWithColliders() const {
        std::vector<uint32_t> tiles;
        for (const auto& [tile, details] : m_Details) {
            if (!details.Colliders.empty())
                tiles.push_back(tile);
        }

        return tiles;
    }

    void TileSet::AddTag(uint32_t tile, const std::string& tag) {
        m_Details[tile].Tags.insert(tag);
        MarkDirty();
    }

    void TileSet::RemoveTag(uint32_t tile, const std::string& tag) {
        m_Details[tile].Tags.erase(tag);
        MarkDirty();
    }

    bool TileSet::HasTag(uint32_t tile, const std::string& tag) const {
        auto details = m_Details.find(tile);

        return details != m_Details.end() && details->second.Tags.count(tag) > 0;
    }

    void TileSet::Serialize(YAML::Node& data) const {
        data[TileSetKeys::Texture] = m_Texture;
        data[TileSetKeys::TileSize] = Vec2i((int)m_TileWidth, (int)m_TileHeight);
        data[TileSetKeys::Margin] = m_Margin;
        data[TileSetKeys::Spacing] = m_Spacing;

        for (const auto& [tile, details] : m_Details) {
            if (details.Tags.empty() && details.Colliders.empty())
                continue;

            YAML::Node node;
            node[TileSetKeys::Tile] = tile;

            for (const std::string& tag : details.Tags)
                node[TileSetKeys::Tags].push_back(tag);
            if (!details.Tags.empty())
                node[TileSetKeys::Tags].SetStyle(YAML::EmitterStyle::Flow);

            if (!details.Colliders.empty())
                node[TileSetKeys::Colliders] = details.Colliders;

            data[TileSetKeys::Tiles].push_back(node);
        }
    }

    bool TileSet::Deserialize(const YAML::Node& data, uint32_t version) {
        Vec2i tileSize = data[TileSetKeys::TileSize].as<Vec2i>();
        int margin = data[TileSetKeys::Margin].as<int>(0);
        int spacing = data[TileSetKeys::Spacing].as<int>(0);
        if (tileSize.X <= 0 || tileSize.Y <= 0 || margin < 0 || spacing < 0)
            return false;

        m_TileWidth = (uint32_t)tileSize.X;
        m_TileHeight = (uint32_t)tileSize.Y;
        m_Margin = (uint32_t)margin;
        m_Spacing = (uint32_t)spacing;

        for (const YAML::Node& node : data[TileSetKeys::Tiles]) {
            int tile = node[TileSetKeys::Tile].as<int>();
            if (tile < 0)
                return false;

            TileDetails& details = m_Details[(uint32_t)tile];
            for (const YAML::Node& tag : node[TileSetKeys::Tags])
                details.Tags.insert(tag.as<std::string>());

            if (node[TileSetKeys::Colliders])
                details.Colliders = node[TileSetKeys::Colliders].as<std::vector<Collider2D>>();
        }

        m_Texture = data[TileSetKeys::Texture].as<AssetRef<TextureAsset>>();

        return true;
    }
}
