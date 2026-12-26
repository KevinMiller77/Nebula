#include <algorithm>
#include <cfloat>
#include <cmath>

#include <doctest/doctest.h>

#include <Physics/CollisionShape2D.h>

using namespace Thane;

namespace {
    float DistanceToSegment(const Vec2f& point, const Vec2f& start, const Vec2f& end) {
        Vec2f along = end - start, offset = point - start;
        float length = along.X * along.X + along.Y * along.Y;
        float t = length > 0.0f ? std::clamp((offset.X * along.X + offset.Y * along.Y) / length, 0.0f, 1.0f) : 0.0f;

        return std::hypot(offset.X - along.X * t, offset.Y - along.Y * t);
    }
}

TEST_SUITE("CollisionShape2D") {
    TEST_CASE("The outline of a polygon is its corners") {
        CollisionShape2D box = CollisionShape2D::Box({ 1.0f, 2.0f }, { 3.0f, 4.0f });

        CHECK(box.GetOutline() == box.Points);
    }

    TEST_CASE("The outline of a round shape follows its edge all the way around") {
        Vec2f start(5.0f, 5.0f), end = start;
        CollisionShape2D shape = CollisionShape2D::Circle(start, 2.0f);

        SUBCASE("Circle") {}
        SUBCASE("Slanted capsule") {
            end = { 8.0f, 9.0f };
            shape = CollisionShape2D::Capsule(start, end, 2.0f);
        }

        float left = FLT_MAX, right = -FLT_MAX;
        for (const Vec2f& point : shape.GetOutline()) {
            CHECK(DistanceToSegment(point, start, end) == doctest::Approx(2.0f));
            left = std::min(left, point.X);
            right = std::max(right, point.X);
        }

        CHECK(left == doctest::Approx(start.X - 2.0f).epsilon(0.01));
        CHECK(right == doctest::Approx(end.X + 2.0f).epsilon(0.01));
    }

    TEST_CASE("A shape without points has no outline") {
        CollisionShape2D shape;
        shape.Type = CollisionShape2D::ShapeType::Circle;

        CHECK(shape.GetOutline().empty());
    }
}
