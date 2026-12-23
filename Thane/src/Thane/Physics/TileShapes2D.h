#pragma once

#include <map>
#include <string>
#include <vector>

#include <Asset/TileMap.h>
#include <Core/Ref.h>
#include <Math/Math.h>
#include <Physics/ConvexShape2D.h>

namespace Thane {
    class TileShapes2D {
    public:
        TileShapes2D(const Ref<TileMap>& map, const std::string& tag);

        std::vector<ConvexShape2D> FindNear(const AABB2D& area) const;
        AABB2D GetBounds() const;

    private:
        Ref<TileMap> m_Map;

        std::map<int32_t, std::vector<ConvexShape2D>> m_PiecesByTile;
        float m_Overhang = 0.0f;
    };
}
