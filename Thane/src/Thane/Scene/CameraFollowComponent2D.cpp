#include "CameraFollowComponent2D.h"

#include <algorithm>
#include <cmath>

#include <Scene/Components.h>
#include <Utils/Logging.h>

namespace Thane {
    static float GetPastDeadZone(float distance, float deadZone) {
        return distance - std::clamp(distance, -deadZone, deadZone);
    }

    static float KeepViewInside(float middle, float viewLength, float min, float max) {
        if (max - min <= viewLength)
            return (min + max) * 0.5f;

        return std::clamp(middle, min + viewLength * 0.5f, max - viewLength * 0.5f);
    }

    // DeadZone is how far the target may be from the middle. Smoothing is the seconds in which half of the way is made up.
    // A target that moves further than JumpDistance in one frame was teleported. It is a part of the view: 0.5 is half of it.
    void CameraFollowComponent2D::MoveCamera(Entity camera, const Vec2f& viewSize, float ts) {
        if (!Target.IsValid())
            return;

        if (!camera.HasComponent<RootEntityComponent>()) {
            if (!m_HasReportedParent)
                LOG_ERR("[Camera] %s has a parent, so it can't follow anything\n", camera.GetName().c_str());

            m_HasReportedParent = true;
            return;
        }

        Vec3f drawn = Target.GetDrawnTransform().Translation;
        Vec3f& translation = camera.GetComponent<TransformComponent>().Translation;
        Vec2f target(drawn.X, drawn.Y), position(translation.X, translation.Y);

        bool jumps = m_IsJumping || HasTeleported(target, viewSize);
        m_IsJumping = false;
        m_LastTarget = Target;
        m_LastTargetPosition = target;

        Vec2f goal = target;
        if (!jumps)
            goal = position + Vec2f(GetPastDeadZone(target.X - position.X, DeadZone.X), GetPastDeadZone(target.Y - position.Y, DeadZone.Y));
        goal = KeepInBounds(goal, viewSize);

        float madeUp = jumps || Smoothing <= 0.0f ? 1.0f : 1.0f - std::pow(0.5f, ts / Smoothing);
        position = KeepInBounds(position + (goal - position) * madeUp, viewSize);

        translation.X = position.X;
        translation.Y = position.Y;
    }

    bool CameraFollowComponent2D::HasTeleported(const Vec2f& target, const Vec2f& viewSize) const {
        if (Target != m_LastTarget || viewSize == Vec2f())
            return false;

        Vec2f moved = target - m_LastTargetPosition;
        return std::abs(moved.X) > viewSize.X * JumpDistance || std::abs(moved.Y) > viewSize.Y * JumpDistance;
    }

    Vec2f CameraFollowComponent2D::KeepInBounds(const Vec2f& middle, const Vec2f& viewSize) const {
        if (!Bounds)
            return middle;

        return { KeepViewInside(middle.X, viewSize.X, Bounds->Min.X, Bounds->Max.X), KeepViewInside(middle.Y, viewSize.Y, Bounds->Min.Y, Bounds->Max.Y) };
    }
}
