#include "Random.h"

namespace Nebula {
    namespace {
        RandomGenerator s_Shared;
    }

    RandomGenerator::RandomGenerator() : RandomGenerator(std::random_device()()) {}

    RandomGenerator::RandomGenerator(uint32_t seed) : m_Seed(seed), m_Engine(seed) {}

    void RandomGenerator::Seed(uint32_t seed) {
        m_Seed = seed;
        m_Engine.seed(seed);
    }

    uint32_t RandomGenerator::UInt() {
        return m_Engine();
    }

    // std distributions differ between standard libraries, which would break replay across platforms
    int RandomGenerator::Int(int min, int max) {
        uint64_t range = (uint64_t)((int64_t)max - (int64_t)min) + 1;
        return (int)((int64_t)min + (int64_t)(((uint64_t)m_Engine() * range) >> 32));
    }

    float RandomGenerator::Float() {
        return (float)(m_Engine() >> 8) * (1.0f / 16777216.0f);
    }

    float RandomGenerator::Float(float min, float max) {
        return min + (max - min) * Float();
    }

    void Random::Seed(uint32_t seed) { s_Shared.Seed(seed); }
    uint32_t Random::GetSeed() { return s_Shared.GetSeed(); }
    uint32_t Random::UInt() { return s_Shared.UInt(); }
    int Random::Int(int min, int max) { return s_Shared.Int(min, max); }
    float Random::Float() { return s_Shared.Float(); }
    float Random::Float(float min, float max) { return s_Shared.Float(min, max); }
}
