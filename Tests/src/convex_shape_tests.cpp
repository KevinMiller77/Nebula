#include <cfloat>
#include <cmath>

#include <doctest/doctest.h>

#include "random_shapes.h"

using namespace Thane;

namespace {
    const ConvexShape2D s_Circle  = { { { 0.0f, 0.0f } }, 1.0f };
    const ConvexShape2D s_Capsule = { { { -1.0f, 0.0f }, { 1.0f, 0.0f } }, 0.5f };
    const ConvexShape2D s_Box     = { { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } }, 0.0f };

    ConvexShape2D Moved(ConvexShape2D shape, const Vec2f& by) {
        for (Vec2f& point : shape.Points)
            point += by;

        return shape;
    }

    void CheckSeparation(const Separation2D& found, float gap, const Vec2f& direction, const Vec2f& point) {
        CHECK(found.Gap == doctest::Approx(gap));
        CHECK(found.Direction.X == doctest::Approx(direction.X));
        CHECK(found.Direction.Y == doctest::Approx(direction.Y));
        CHECK(found.Point.X == doctest::Approx(point.X));
        CHECK(found.Point.Y == doctest::Approx(point.Y));
    }

    std::vector<Vec2f> WalkAround(const ConvexShape2D& shape) {
        constexpr int StepsPerSide = 40;

        std::vector<Vec2f> steps;
        for (size_t i = 0; i < shape.Points.size(); i++) {
            Vec2f start = shape.Points[i], side = shape.Points[(i + 1) % shape.Points.size()] - start;
            for (int step = 0; step < StepsPerSide; step++)
                steps.push_back(start + side * ((float)step / StepsPerSide));
        }

        return steps;
    }

    bool IsInside(const Vec2f& point, const ConvexShape2D& shape) {
        if (shape.Points.size() < 3)
            return false;

        for (size_t i = 0; i < shape.Points.size(); i++) {
            Vec2f start = shape.Points[i], end = shape.Points[(i + 1) % shape.Points.size()];
            if (Vec2f::Cross(end - start, point - start) < 0.0f)
                return false;
        }

        return true;
    }
}

TEST_SUITE("ConvexShape2D") {
    TEST_CASE("Shapes that are apart know their gap, direction and middle") {
        CheckSeparation(s_Circle.GetSeparation(Moved(s_Circle, { 3.0f, 0.0f })), 1.0f, { 1.0f, 0.0f }, { 1.5f, 0.0f });
        CheckSeparation(s_Circle.GetSeparation(Moved(s_Capsule, { 0.0f, 2.0f })), 0.5f, { 0.0f, 1.0f }, { 0.0f, 1.25f });
        CheckSeparation(s_Capsule.GetSeparation(Moved(s_Box, { 0.0f, -2.0f })), 0.5f, { 0.0f, -1.0f }, { 0.0f, -0.75f });
        CheckSeparation(s_Box.GetSeparation(Moved(s_Box, { -3.0f, 0.5f })), 1.0f, { -1.0f, 0.0f }, { -1.5f, 0.25f });
    }

    TEST_CASE("Shapes that overlap know the shortest way out") {
        CheckSeparation(s_Circle.GetSeparation(Moved(s_Circle, { 1.5f, 0.0f })), -0.5f, { 1.0f, 0.0f }, { 0.75f, 0.0f });
        CheckSeparation(s_Box.GetSeparation(Moved(s_Box, { 0.5f, 1.75f })), -0.25f, { 0.0f, 1.0f }, { 0.25f, 0.875f });
        CheckSeparation(s_Box.GetSeparation(Moved(s_Circle, { 1.5f, 0.0f })), -0.5f, { 1.0f, 0.0f }, { 0.75f, 0.0f });

        CHECK(s_Circle.GetSeparation(s_Circle).Gap == doctest::Approx(-2.0f));
        CHECK(s_Capsule.GetSeparation(s_Capsule).Gap == doctest::Approx(-1.0f));
    }

    TEST_CASE("Random shapes agree with walking around their edges") {
        Random::Seed(1);

        for (int i = 0; i < 3000; i++) {
            ConvexShape2D first = RandomShape(), second = RandomShape();

            float distance = FLT_MAX;
            bool crosses = false;
            for (const Vec2f& a : WalkAround(first)) {
                crosses = crosses || IsInside(a, second);
                for (const Vec2f& b : WalkAround(second)) {
                    crosses = crosses || IsInside(b, first);
                    distance = std::min(distance, (b - a).Magnitude());
                }
            }

            float gap = first.GetSeparation(second).Gap;
            if (!crosses && distance > 0.1f)
                REQUIRE(gap == doctest::Approx(distance - first.Radius - second.Radius).epsilon(0.02));
            if (crosses)
                REQUIRE(gap < 0.01f);
        }
    }

    TEST_CASE("Random shapes give the mirrored answer when swapped, and come apart along it") {
        Random::Seed(2);

        for (int i = 0; i < 3000; i++) {
            ConvexShape2D first = RandomShape(), second = RandomShape();
            Separation2D found = first.GetSeparation(second);
            REQUIRE(second.GetSeparation(first).Gap == doctest::Approx(found.Gap).epsilon(0.001));

            ConvexShape2D freed = Moved(first, found.Direction * found.Gap);
            REQUIRE(std::abs(freed.GetSeparation(second).Gap) < 0.001f);
        }
    }

    TEST_CASE("The bounds hold the whole shape") {
        AABB2D bounds = s_Capsule.GetBounds();
        CHECK(bounds.Min == Vec2f(-1.5f, -0.5f));
        CHECK(bounds.Max == Vec2f(1.5f, 0.5f));

        CHECK(bounds.Overlaps(s_Box.GetBounds()));
        CHECK_FALSE(bounds.Overlaps(Moved(s_Box, { 0.0f, 3.0f }).GetBounds()));
    }
}
