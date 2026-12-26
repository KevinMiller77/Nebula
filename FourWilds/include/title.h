#pragma once

#include <fourwilds_common.h>

namespace Title {
    class Fade : public Thane::NativeScript {
    public:
        static constexpr float HoldSeconds = 3.5f;
        static constexpr float FadeSeconds = 1.5f;

        static constexpr float TopMargin = 120.0f;

    protected:
        void OnCreate() override;
        void OnUpdate(float ts) override;

    private:
        float m_Time = 0.0f;
    };
}
