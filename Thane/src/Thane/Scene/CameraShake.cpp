#include "CameraShake.h"

#include <algorithm>
#include <cmath>

namespace Thane {
    // An angle that never comes back to the same directions, so a shake looks random but is the same in every replay.
    static constexpr float s_GoldenAngle = 2.39996323f;

    static Vec2f GetSwingEnd(float swing) {
        if (swing == 0.0f)
            return {};

        return { std::cos(swing * s_GoldenAngle), std::sin(swing * s_GoldenAngle) };
    }

    // Strength is how far it goes at most, in world units. It fades out over the seconds.
    void CameraShake::Start(float strength, float seconds, float swingsPerSecond) {
        if (seconds > 0.0f)
            m_Shakes.push_back({ strength, seconds, swingsPerSecond });
    }

    void CameraShake::Update(float ts) {
        for (Shake& shake : m_Shakes)
            shake.Passed += ts;

        m_Shakes.erase(std::remove_if(m_Shakes.begin(), m_Shakes.end(), [](const Shake& shake) { return shake.Passed >= shake.Seconds; }), m_Shakes.end());
    }

    // Shakes don't add up. The strongest one counts.
    Vec2f CameraShake::GetOffset() const {
        auto strongest = std::max_element(m_Shakes.begin(), m_Shakes.end(), [](const Shake& left, const Shake& right) { return left.GetStrengthLeft() < right.GetStrengthLeft(); });
        if (strongest == m_Shakes.end())
            return {};

        float swings = strongest->Passed * strongest->SwingsPerSecond;
        float swing = std::floor(swings), way = swings - swing;
        float eased = way * way * (3.0f - 2.0f * way);

        Vec2f from = GetSwingEnd(swing), to = GetSwingEnd(swing + 1.0f);
        return (from + (to - from) * eased) * strongest->GetStrengthLeft();
    }
}
