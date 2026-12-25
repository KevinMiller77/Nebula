#include "Random.h"

#include <random>

namespace Thane {
    namespace {
        // SplitMix64: any number of the row can be worked out without the ones before it
        uint32_t NumberAt(uint32_t seed, uint64_t position) {
            uint64_t mixed = seed + position * 0x9E3779B97F4A7C15ull;

            mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9ull;
            mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBull;
            mixed ^= mixed >> 31;

            return (uint32_t)(mixed >> 32);
        }

        RandomGenerator s_Shared;
    }

    RandomGenerator::RandomGenerator() : RandomGenerator(std::random_device()()) {}

    RandomGenerator::RandomGenerator(uint32_t seed) : m_Seed(seed) {}

    // With the count of a generator that had this seed, it goes on where that one was
    void RandomGenerator::Seed(uint32_t seed, uint64_t usedNumbers) {
        m_Seed = seed;
        m_UsedNumbers = usedNumbers;
    }

    uint32_t RandomGenerator::UInt() {
        m_UsedNumbers++;
        return NumberAt(m_Seed, m_UsedNumbers);
    }

    // std distributions differ between standard libraries, which would break replay across platforms
    int RandomGenerator::Int(int min, int max) {
        uint64_t range = (uint64_t)((int64_t)max - (int64_t)min) + 1;
        return (int)((int64_t)min + (int64_t)(((uint64_t)UInt() * range) >> 32));
    }

    float RandomGenerator::Float() {
        return (float)(UInt() >> 8) * (1.0f / 16777216.0f);
    }

    float RandomGenerator::Float(float min, float max) {
        return min + (max - min) * Float();
    }

    void Random::Seed(uint32_t seed, uint64_t usedNumbers) { s_Shared.Seed(seed, usedNumbers); }
    uint32_t Random::GetSeed() { return s_Shared.GetSeed(); }
    uint64_t Random::GetUsedNumbers() { return s_Shared.GetUsedNumbers(); }
    uint32_t Random::UInt() { return s_Shared.UInt(); }
    int Random::Int(int min, int max) { return s_Shared.Int(min, max); }
    float Random::Float() { return s_Shared.Float(); }
    float Random::Float(float min, float max) { return s_Shared.Float(min, max); }
}
