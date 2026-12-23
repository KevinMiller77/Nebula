#include "FramePacer.h"

#include <algorithm>
#include <cmath>

namespace Nebula {

    float FramePacer::Next(float measured, float refreshInterval, bool vsync)
    {
        m_Samples[m_NextSample] = measured;
        m_NextSample = (m_NextSample + 1) % SampleCount;
        m_SamplesTaken = std::min(m_SamplesTaken + 1, SampleCount);

        float offset = 0.0f;
        if (!vsync || refreshInterval <= 0.0f || !FindPhase(refreshInterval, offset))
        {
            float owed = measured + m_Carry;
            m_Carry = 0.0f;
            return std::max(0.0f, owed);
        }

        m_Carry += measured;
        float paced = std::max(1.0f, std::round((m_Carry - offset) / refreshInterval)) * refreshInterval;
        m_Carry -= paced;

        // Far off means frames aren't following the display (moved screens, throttled), so start over
        if (std::fabs(m_Carry) > 2.0f * refreshInterval)
        {
            m_Carry = 0.0f;
        }

        return paced;
    }

    // On a synced display frames land on refresh ticks, so where they fall within a refresh stays put.
    // A VRR display or a game setting its own rhythm moves it around. Dropped frames don't.
    bool FramePacer::FindPhase(float refreshInterval, float& offset) const
    {
        if (m_SamplesTaken < SampleCount)
        {
            return false;
        }

        const float turn = 6.2831853f;

        float time = 0.0f;
        float angle = 0.0f;
        float x = 0.0f;
        float y = 0.0f;
        for (size_t i = 0; i < SampleCount; i++)
        {
            time += m_Samples[(m_NextSample + i) % SampleCount];
            angle = turn * std::fmod(time, refreshInterval) / refreshInterval;
            x += std::cos(angle);
            y += std::sin(angle);
        }

        float fromTypical = std::remainder(angle - std::atan2(y, x), turn);
        offset = fromTypical / turn * refreshInterval;

        return std::sqrt(x * x + y * y) / SampleCount > 0.5f;
    }

}
