#pragma once

#include <cotf_common.h>

namespace Title {
    class Fade : public Nebula::ScriptableEntity {
    protected:
        void OnUpdate(float ts) override;

    private:
        float m_Time = 0.0f;
    };

    struct ETitle : Nebula::Entity {
        static constexpr float HoldSeconds = 2.0f;
        static constexpr float FadeSeconds = 1.5f;

        static constexpr float TopMargin = 120.0f;

        ETitle() = default;
        ETitle(Nebula::Entity entity);
    };
}
