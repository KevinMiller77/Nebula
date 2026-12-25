#pragma once

#include <optional>

#include <Math/AABB2D.h>
#include <Math/Math.h>

#include "Entity.h"

namespace Thane {
    class CameraFollowComponent2D {
    public:
        Entity Target;

        Vec2f DeadZone;
        float Smoothing = 0.0f;
        std::optional<AABB2D> Bounds;
        float JumpDistance = 0.5f;

        CameraFollowComponent2D() = default;
        CameraFollowComponent2D(Entity target) : Target(target) {}

        void JumpToTarget() { m_IsJumping = true; }

        void MoveCamera(Entity camera, const Vec2f& viewSize, float ts);

    private:
        bool HasTeleported(const Vec2f& target, const Vec2f& viewSize) const;
        Vec2f KeepInBounds(const Vec2f& middle, const Vec2f& viewSize) const;

        bool m_IsJumping = true;
        bool m_HasReportedParent = false;

        Entity m_LastTarget;
        Vec2f m_LastTargetPosition;
    };
}
