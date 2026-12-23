#pragma once

#include "Vec2.h"

namespace Nebula {
    // Angles in degrees, counter-clockwise from +X
    namespace Direction {
        constexpr float East = 0.0f;
        constexpr float NorthEast = 45.0f;
        constexpr float North = 90.0f;
        constexpr float NorthWest = 135.0f;
        constexpr float West = 180.0f;
        constexpr float SouthWest = 225.0f;
        constexpr float South = 270.0f;
        constexpr float SouthEast = 315.0f;

        float FromVector(const Vec2f& direction);
    }
}
