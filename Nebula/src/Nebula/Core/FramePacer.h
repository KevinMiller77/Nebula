#pragma once

#include <array>
#include <cstddef>

namespace Nebula {

    // With VSync on, frames are shown a whole number of refreshes apart even when the measured
    // times jitter, so this hands out those whole refreshes and carries the rest into later frames
    class FramePacer
    {
    public:
        float Next(float measured, float refreshInterval, bool vsync);

    private:
        // False when frames don't follow the refresh; offset is how far the newest frame is from its tick
        bool FindPhase(float refreshInterval, float& offset) const;

        static constexpr size_t SampleCount = 30;

        std::array<float, SampleCount> m_Samples = {};
        size_t m_NextSample = 0;
        size_t m_SamplesTaken = 0;
        float m_Carry = 0.0f;
    };

}
