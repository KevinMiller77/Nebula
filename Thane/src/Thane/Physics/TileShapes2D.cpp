#include "TileShapes2D.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    TileShapes2D::TileShapes2D(const Ref<TileMap>& map, const std::string& tag)
        : m_Map(map) {
        const Ref<TileSet>& tiles = map->GetTileSet();
        AABB2D corner = { { 0.0f, -map->GetTileSize() }, { map->GetTileSize(), 0.0f } };

        for (uint32_t tile : tiles->GetTilesWithColliders()) {
            for (const Collider2D& drawn : tiles->GetColliders(tile)) {
                if (drawn.Tag != tag || !drawn.Enabled)
                    continue;

                CollisionShape2D shape = drawn.Shape;
                shape.Radius *= map->GetTileSize() / (float)tiles->GetTileWidth();
                for (Vec2f& point : shape.Points)
                    point = map->GetPixelFromCorner(0, 0, point);

                for (const ConvexShape2D& piece : ConvexShape2D::Split(shape)) {
                    AABB2D bounds = piece.GetBounds();
                    m_Overhang = std::max({ m_Overhang, corner.Min.X - bounds.Min.X, corner.Min.Y - bounds.Min.Y, bounds.Max.X - corner.Max.X, bounds.Max.Y - corner.Max.Y });
                    m_PiecesByTile[(int32_t)tile].push_back(piece);
                }
            }
        }
    }

    AABB2D TileShapes2D::GetBounds() const {
        AABB2D map = { { 0.0f, (float)m_Map->GetHeight() * -m_Map->GetTileSize() }, { (float)m_Map->GetWidth() * m_Map->GetTileSize(), 0.0f } };

        return map.GetGrown(m_Overhang);
    }

    std::vector<ConvexShape2D> TileShapes2D::FindNear(const AABB2D& area) const {
        AABB2D reach = area.GetGrown(m_Overhang);
        auto getCell = [&](float distance, uint32_t count) { return (int32_t)std::clamp(std::floor(distance / m_Map->GetTileSize()), -1.0f, (float)count); };

        int32_t left = std::max(getCell(reach.Min.X, m_Map->GetWidth()), 0);
        int32_t right = std::min(getCell(reach.Max.X, m_Map->GetWidth()), (int32_t)m_Map->GetWidth() - 1);
        int32_t top = std::max(getCell(-reach.Max.Y, m_Map->GetHeight()), 0);
        int32_t bottom = std::min(getCell(-reach.Min.Y, m_Map->GetHeight()), (int32_t)m_Map->GetHeight() - 1);

        std::vector<ConvexShape2D> found;
        for (int32_t y = top; y <= bottom; y++) {
            for (int32_t x = left; x <= right; x++) {
                Vec2f corner((float)x * m_Map->GetTileSize(), (float)y * -m_Map->GetTileSize());
                for (const TileMapLayer& layer : m_Map->GetLayers()) {
                    auto pieces = m_PiecesByTile.find(layer.Tiles[(size_t)y * m_Map->GetWidth() + x]);
                    if (pieces == m_PiecesByTile.end())
                        continue;

                    for (const ConvexShape2D& piece : pieces->second) {
                        ConvexShape2D placed = piece.GetMoved(corner);
                        if (placed.GetBounds().Overlaps(area))
                            found.push_back(placed);
                    }
                }
            }
        }

        return found;
    }
}
