#pragma once

#include <fourwilds_common.h>

namespace Title {
    class Fade : public Thane::ScriptableEntity {
    protected:
        void OnUpdate(float ts) override;

    private:
        float m_Time = 0.0f;
    };

    struct ETitle : Thane::Entity {
        static constexpr float HoldSeconds = 2.0f;
        static constexpr float FadeSeconds = 1.5f;

        static constexpr float TopMargin = 120.0f;

        ETitle() = default;
        ETitle(Thane::Entity entity);
    };
}
