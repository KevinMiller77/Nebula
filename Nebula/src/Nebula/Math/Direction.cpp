#include "Direction.h"

#include <cmath>

#include "MathCommon.h"

namespace Nebula {
    float Direction::FromVector(const Vec2f& direction) {
        float angle = std::atan2(direction.Y, direction.X) * 180.0f / MATH_PI;
        if (angle < 0.0f)
            angle += 360.0f;

        return angle;
    }
}
