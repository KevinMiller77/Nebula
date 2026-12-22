#pragma once

#include <cstdint>

namespace Nebula {
    // One shared generator. Autopilot records and replays its seed, so game rolls repeat with the input
    class Random {
    public:
        static void Seed(uint32_t seed);
        static uint32_t GetSeed();

        static uint32_t UInt();
        // Inclusive of both ends
        static int Int(int min, int max);
        // In [0, 1)
        static float Float();
        static float Float(float min, float max);
    };
}
