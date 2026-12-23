#pragma once

#include <fourwilds_common.h>

namespace FollowCamera {
    struct FollowTarget {
        Thane::Entity Target;
    };

    class Follow : public Thane::ScriptableEntity {
    protected:
        void OnUpdate(float ts) override;
    };

    struct ECamera : Thane::Entity {
        static constexpr float ViewHeight = 11.25f;

        ECamera() = default;
        ECamera(Thane::Entity entity, Thane::Entity target);
    };
}
