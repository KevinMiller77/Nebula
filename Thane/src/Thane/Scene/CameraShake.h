#pragma once

#include <vector>

#include <Math/Math.h>

namespace Thane {
    class CameraShake {
    public:
        void Start(float strength, float seconds, float swingsPerSecond = 20.0f);
        void Stop() { m_Shakes.clear(); }

        void Update(float ts);
        Vec2f GetOffset() const;

    private:
        struct Shake {
            float Strength;
            float Seconds;
            float SwingsPerSecond;
            float Passed = 0.0f;

            float GetStrengthLeft() const { return Strength * (1.0f - Passed / Seconds); }
        };

        std::vector<Shake> m_Shakes;
    };
}
