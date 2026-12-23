#pragma once

#include <Physics/ConvexShape2D.h>
#include <Utils/Random.h>

inline Thane::Vec2f RandomPoint(const Thane::Vec2f& center, float reach) {
    return center + Thane::Vec2f(Thane::Random::Float(-reach, reach), Thane::Random::Float(-reach, reach));
}

inline Thane::ConvexShape2D RandomShape() {
    Thane::Vec2f center = RandomPoint({ 0.0f, 0.0f }, 2.0f);

    switch (Thane::Random::Int(0, 3)) {
        case 0: return { { center }, Thane::Random::Float(0.1f, 0.8f) };
        case 1: return { { center, RandomPoint(center, 1.0f) }, Thane::Random::Float(0.1f, 0.5f) };
        case 2: {
            Thane::Vec2f size(Thane::Random::Float(0.2f, 2.0f), Thane::Random::Float(0.2f, 2.0f));
            return { { center, center + Thane::Vec2f(size.X, 0.0f), center + size, center + Thane::Vec2f(0.0f, size.Y) }, 0.0f };
        }
        default: {
            Thane::Vec2f a = RandomPoint(center, 1.0f), b = RandomPoint(center, 1.0f), c = RandomPoint(center, 1.0f);
            return { Thane::Vec2f::Cross(b - a, c - a) > 0.0f ? std::vector<Thane::Vec2f> { a, b, c } : std::vector<Thane::Vec2f> { a, c, b }, 0.0f };
        }
    }
}
