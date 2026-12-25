#pragma once

#include <cstdint>

namespace Thane {
    class RandomGenerator {
    public:
        RandomGenerator();
        explicit RandomGenerator(uint32_t seed);

        void Seed(uint32_t seed, uint64_t usedNumbers = 0);
        uint32_t GetSeed() const { return m_Seed; }
        uint64_t GetUsedNumbers() const { return m_UsedNumbers; }

        uint32_t UInt();
        // Inclusive of both ends
        int Int(int min, int max);
        // In [0, 1)
        float Float();
        float Float(float min, float max);

    private:
        uint32_t m_Seed;
        uint64_t m_UsedNumbers = 0;
    };

    class Random {
    public:
        static void Seed(uint32_t seed, uint64_t usedNumbers = 0);
        static uint32_t GetSeed();
        static uint64_t GetUsedNumbers();

        static uint32_t UInt();
        static int Int(int min, int max);
        static float Float();
        static float Float(float min, float max);
    };
}
