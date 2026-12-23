#include <algorithm>
#include <cfloat>
#include <cmath>

#include <doctest/doctest.h>

#include "random_shapes.h"

using namespace Thane;

namespace {
    const std::string s_Tag = "Solid";

    const ConvexShape2D s_Circle  = { { { 0.0f, 0.0f } }, 1.0f };
    const ConvexShape2D s_Capsule = { { { -1.0f, 0.0f }, { 1.0f, 0.0f } }, 0.5f };
    const ConvexShape2D s_Box     = { { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } }, 0.0f };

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
        CheckSeparation(s_Circle.GetSeparation(s_Circle.GetMoved({ 3.0f, 0.0f })), 1.0f, { 1.0f, 0.0f }, { 1.5f, 0.0f });
        CheckSeparation(s_Circle.GetSeparation(s_Capsule.GetMoved({ 0.0f, 2.0f })), 0.5f, { 0.0f, 1.0f }, { 0.0f, 1.25f });
        CheckSeparation(s_Capsule.GetSeparation(s_Box.GetMoved({ 0.0f, -2.0f })), 0.5f, { 0.0f, -1.0f }, { 0.0f, -0.75f });
        CheckSeparation(s_Box.GetSeparation(s_Box.GetMoved({ -3.0f, 0.5f })), 1.0f, { -1.0f, 0.0f }, { -1.5f, 0.25f });
    }

    TEST_CASE("Shapes that overlap know the shortest way out") {
        CheckSeparation(s_Circle.GetSeparation(s_Circle.GetMoved({ 1.5f, 0.0f })), -0.5f, { 1.0f, 0.0f }, { 0.75f, 0.0f });
        CheckSeparation(s_Box.GetSeparation(s_Box.GetMoved({ 0.5f, 1.75f })), -0.25f, { 0.0f, 1.0f }, { 0.25f, 0.875f });
        CheckSeparation(s_Box.GetSeparation(s_Circle.GetMoved({ 1.5f, 0.0f })), -0.5f, { 1.0f, 0.0f }, { 0.75f, 0.0f });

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

            ConvexShape2D freed = first.GetMoved(found.Direction * found.Gap);
            REQUIRE(std::abs(freed.GetSeparation(second).Gap) < 0.001f);
        }
    }

    TEST_CASE("Shapes that don't curve inwards stay in one piece") {
        CHECK(ConvexShape2D::Split(CollisionShape2D::Circle({ 1.0f, 2.0f }, 3.0f, s_Tag)).size() == 1);
        CHECK(ConvexShape2D::Split(CollisionShape2D::Capsule({ 1.0f, 2.0f }, { 5.0f, 2.0f }, 3.0f, s_Tag)).size() == 1);

        std::vector<ConvexShape2D> clockwise = ConvexShape2D::Split(CollisionShape2D::Polygon({ { 0.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f } }, s_Tag));
        REQUIRE(clockwise.size() == 1);
        CHECK(clockwise.front().Points.size() == 4);
        CHECK(clockwise.front().GetSeparation(s_Circle.GetMoved({ 3.0f, 0.5f })).Gap == doctest::Approx(1.0f));
    }

    TEST_CASE("A shape that curves inwards is hollow where it was drawn hollow") {
        std::vector<Vec2f> corners = { { 0.0f, 0.0f }, { 4.0f, 0.0f }, { 4.0f, 3.0f }, { 3.0f, 3.0f }, { 3.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 3.0f }, { 0.0f, 3.0f } };

        SUBCASE("Counterclockwise") {}
        SUBCASE("Clockwise") { std::reverse(corners.begin(), corners.end()); }

        auto touches = [&](const Vec2f& point) {
            std::vector<ConvexShape2D> pieces = ConvexShape2D::Split(CollisionShape2D::Polygon(corners, s_Tag));
            return std::any_of(pieces.begin(), pieces.end(), [&](const ConvexShape2D& piece) { return piece.GetSeparation({ { point }, 0.1f }).Gap < 0.0f; });
        };

        CHECK(touches({ 0.5f, 2.5f }));
        CHECK(touches({ 2.0f, 0.5f }));
        CHECK(touches({ 3.5f, 2.5f }));
        CHECK_FALSE(touches({ 2.0f, 2.0f }));
        CHECK_FALSE(touches({ 2.0f, 1.2f }));
    }

    TEST_CASE("A polygon that crosses itself is filled in") {
        std::vector<ConvexShape2D> pieces = ConvexShape2D::Split(CollisionShape2D::Polygon({ { 0.0f, 0.0f }, { 2.0f, 2.0f }, { 2.0f, 0.0f }, { 0.0f, 2.0f } }, s_Tag));
        REQUIRE(pieces.size() == 1);
        CHECK(pieces.front().Points.size() == 4);
    }

    TEST_CASE("The bounds hold the whole shape") {
        AABB2D bounds = s_Capsule.GetBounds();
        CHECK(bounds.Min == Vec2f(-1.5f, -0.5f));
        CHECK(bounds.Max == Vec2f(1.5f, 0.5f));

        CHECK(bounds.Overlaps(s_Box.GetBounds()));
        CHECK_FALSE(bounds.Overlaps(s_Box.GetMoved({ 0.0f, 3.0f }).GetBounds()));
    }

    TEST_CASE("A moving shape stops where it first touches") {
        std::optional<CastHit2D> hit = s_Circle.Cast({ 4.0f, 0.0f }, s_Box.GetMoved({ 4.0f, 0.0f }));
        REQUIRE(hit);
        CHECK(hit->Fraction == doctest::Approx(0.5f));
        CHECK(hit->Direction == Vec2f(1.0f, 0.0f));

        CHECK_FALSE(s_Circle.Cast({ 1.0f, 0.0f }, s_Box.GetMoved({ 4.0f, 0.0f })));
        CHECK_FALSE(s_Circle.Cast({ -4.0f, 0.0f }, s_Box.GetMoved({ 4.0f, 0.0f })));
        CHECK_FALSE(s_Circle.Cast({ 0.0f, 0.0f }, s_Box.GetMoved({ 4.0f, 0.0f })));
    }

    TEST_CASE("A fast shape can't jump over a thin one") {
        ConvexShape2D wall = { { { 5.0f, -1.0f }, { 5.01f, -1.0f }, { 5.01f, 1.0f }, { 5.0f, 1.0f } }, 0.0f };

        std::optional<CastHit2D> hit = s_Circle.Cast({ 1000.0f, 0.0f }, wall);
        REQUIRE(hit);
        CHECK(hit->Fraction * 1000.0f == doctest::Approx(4.0f));
    }

    TEST_CASE("A shape slides past the end of another") {
        CHECK_FALSE(s_Box.Cast({ 10.0f, 0.0f }, s_Box.GetMoved({ 5.0f, 2.01f })));
        CHECK(s_Box.Cast({ 10.0f, 0.0f }, s_Box.GetMoved({ 5.0f, 1.99f })));
    }

    TEST_CASE("Random moving shapes agree with moving in small steps") {
        constexpr int Steps = 200;
        Random::Seed(3);

        for (int i = 0; i < 3000; i++) {
            ConvexShape2D first = RandomShape(), second = RandomShape();
            if (first.GetSeparation(second).Gap < 0.01f)
                continue;

            Vec2f motion = RandomPoint({ 0.0f, 0.0f }, 5.0f);
            std::optional<CastHit2D> hit = first.Cast(motion, second);
            if (hit)
                REQUIRE(std::abs(first.GetMoved(motion * hit->Fraction).GetSeparation(second).Gap) < 0.001f);

            for (int step = 0; step <= Steps; step++) {
                float fraction = (float)step / Steps;
                if (first.GetMoved(motion * fraction).GetSeparation(second).Gap > -0.001f)
                    continue;

                REQUIRE(hit);
                REQUIRE(hit->Fraction <= fraction);
                break;
            }
        }
    }
}
