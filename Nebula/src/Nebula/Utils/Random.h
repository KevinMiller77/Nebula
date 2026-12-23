#pragma once

#include <cstdint>
#include <random>

namespace Nebula {
    class RandomGenerator {
    public:
        RandomGenerator();
        explicit RandomGenerator(uint32_t seed);

        void Seed(uint32_t seed);
        uint32_t GetSeed() const { return m_Seed; }

        uint32_t UInt();
        // Inclusive of both ends
        int Int(int min, int max);
        // In [0, 1)
        float Float();
        float Float(float min, float max);

    private:
        uint32_t m_Seed;
        std::mt19937 m_Engine;
    };

    class Random {
    public:
        static void Seed(uint32_t seed);
        static uint32_t GetSeed();

        static uint32_t UInt();
        static int Int(int min, int max);
        static float Float();
        static float Float(float min, float max);
    };
}
