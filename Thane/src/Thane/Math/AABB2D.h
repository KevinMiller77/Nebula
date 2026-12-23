#pragma once

#include "Vec2.h"

namespace Thane {
    struct AABB2D {
        Vec2f Min;
        Vec2f Max;

        bool Overlaps(const AABB2D& other) const {
            return Min.X <= other.Max.X && other.Min.X <= Max.X && Min.Y <= other.Max.Y && other.Min.Y <= Max.Y;
        }
    };
}
