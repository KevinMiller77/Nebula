#pragma once

#include <algorithm>

#include "Vec2.h"

namespace Thane {
    struct AABB2D {
        Vec2f Min;
        Vec2f Max;

        bool Overlaps(const AABB2D& other) const {
            return Min.X <= other.Max.X && other.Min.X <= Max.X && Min.Y <= other.Max.Y && other.Min.Y <= Max.Y;
        }

        AABB2D GetMoved(const Vec2f& offset) const { return { Min + offset, Max + offset }; }
        AABB2D GetGrown(float distance) const { return { Min - Vec2f(distance), Max + Vec2f(distance) }; }

        AABB2D GetUnion(const AABB2D& other) const {
            return {
                { std::min(Min.X, other.Min.X), std::min(Min.Y, other.Min.Y) },
                { std::max(Max.X, other.Max.X), std::max(Max.Y, other.Max.Y) }
            };
        }
    };
}
