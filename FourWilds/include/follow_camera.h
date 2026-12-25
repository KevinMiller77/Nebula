#pragma once

#include <fourwilds_common.h>

namespace FollowCamera {
    struct ECamera : Thane::Entity {
        static constexpr float ViewHeight = 11.25f;
        static constexpr float Smoothing = 0.08f;

        ECamera() = default;
        ECamera(Thane::Entity entity, Thane::Entity target, const Thane::AABB2D& bounds);
    };
}
