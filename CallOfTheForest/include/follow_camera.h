#pragma once

#include <cotf_common.h>

namespace FollowCamera {
    struct FollowTarget {
        Nebula::Entity Target;
    };

    class Follow : public Nebula::ScriptableEntity {
    protected:
        void OnUpdate(float ts) override;
    };

    struct ECamera : Nebula::Entity {
        static constexpr float ViewHeight = 11.25f;

        ECamera() = default;
        ECamera(Nebula::Entity entity, Nebula::Entity target);
    };
}
