#pragma once

#include <optional>
#include <vector>

#include <Math/Math.h>
#include <Physics/CollisionShape2D.h>

namespace Thane {
    struct Separation2D {
        // Negative when the shapes overlap
        float Gap = 0.0f;

        // From the first shape to the second
        Vec2f Direction;
        Vec2f Point;
    };

    struct CastHit2D {
        float Fraction = 0.0f;
        Vec2f Direction;
    };

    struct ConvexShape2D {
        std::vector<Vec2f> Points;
        float Radius = 0.0f;

        static std::vector<ConvexShape2D> Split(const CollisionShape2D& shape);

        AABB2D GetBounds() const;

        Separation2D GetSeparation(const ConvexShape2D& other) const;

        // Finds nothing when the gap is the reach or more, which is faster than measuring it
        std::optional<Separation2D> FindSeparation(const ConvexShape2D& other, float reach) const;

        // Finds nothing when the shapes already overlap
        std::optional<CastHit2D> Cast(const Vec2f& motion, const ConvexShape2D& target) const;

        Vec2f GetMeetingPoint(const ConvexShape2D& other, const Vec2f& directionToOther) const;

        ConvexShape2D GetMoved(const Vec2f& offset) const;
    };
}
