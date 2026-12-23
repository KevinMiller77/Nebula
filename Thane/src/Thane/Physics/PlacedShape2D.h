#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Math/Math.h>
#include <Physics/ConvexShape2D.h>
#include <Scene/Entity.h>

namespace Thane {
    struct PlacedShape2D {
        uint32_t ID = 0;

        Entity Owner;
        Entity Part;
        std::string Name;
        uint32_t Tag = 0;

        std::vector<ConvexShape2D> LocalPieces;
        std::vector<ConvexShape2D> Pieces;
        AABB2D Bounds;

        void Place(const TransformComponent& world);
    };
}
