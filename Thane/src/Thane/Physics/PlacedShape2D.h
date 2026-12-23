#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>
#include <Physics/ConvexShape2D.h>
#include <Physics/TileShapes2D.h>
#include <Scene/Components.h>

namespace Thane {
    struct PlacedShape2D {
        uint32_t ID = 0;

        Entity Owner;
        Entity Part;
        std::string Name;
        uint32_t Tag = 0;

        std::vector<ConvexShape2D> LocalPieces;
        std::vector<ConvexShape2D> Pieces;

        // Set for a tile map, which has no pieces of its own
        Ref<TileShapes2D> Tiles;

        TransformComponent World;
        AABB2D Bounds;

        void Place(const TransformComponent& world);

        std::vector<ConvexShape2D> FindPiecesNear(const AABB2D& area) const;
    };
}
