#pragma once

#include <vector>

#include <Math/Math.h>

namespace Thane {
    struct Separation2D {
        // Negative when the shapes overlap
        float Gap = 0.0f;

        // From the first shape to the second
        Vec2f Direction;
        Vec2f Point;
    };

    struct ConvexShape2D {
        std::vector<Vec2f> Points;
        float Radius = 0.0f;

        AABB2D GetBounds() const;

        Separation2D GetSeparation(const ConvexShape2D& other) const;
    };
}
