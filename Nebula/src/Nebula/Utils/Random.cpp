#include "Random.h"

#include <random>

namespace Nebula {
    namespace {
        uint32_t s_Seed = std::random_device()();
        std::mt19937 s_Engine(s_Seed);
    }

    void Random::Seed(uint32_t seed) {
        s_Seed = seed;
        s_Engine.seed(seed);
    }

    uint32_t Random::GetSeed() {
        return s_Seed;
    }

    uint32_t Random::UInt() {
        return s_Engine();
    }

    // std distributions differ between standard libraries, which would break replay across platforms
    int Random::Int(int min, int max) {
        uint64_t range = (uint64_t)((int64_t)max - (int64_t)min) + 1;
        return (int)((int64_t)min + (int64_t)(((uint64_t)s_Engine() * range) >> 32));
    }

    float Random::Float() {
        return (float)(s_Engine() >> 8) * (1.0f / 16777216.0f);
    }

    float Random::Float(float min, float max) {
        return min + (max - min) * Float();
    }
}
