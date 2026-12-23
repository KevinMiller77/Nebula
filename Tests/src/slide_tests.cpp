#include <doctest/doctest.h>

#include <Physics/Slide2D.h>
#include <Utils/Random.h>

using namespace Thane;

namespace {
    constexpr float Step = 1.0f / 60.0f;

    const ConvexShape2D Feet   = { { { -0.095f, 0.0f }, { 0.095f, 0.0f } }, 0.125f };
    const ConvexShape2D Square = { { { -0.2f, -0.12f }, { 0.2f, -0.12f }, { 0.2f, 0.12f }, { -0.2f, 0.12f } }, 0.0f };

    ConvexShape2D Box(float x, float y, float width, float height) {
        return { { { x, y }, { x + width, y }, { x + width, y + height }, { x, y + height } }, 0.0f };
    }

    std::vector<BlockingPair2D> Against(const ConvexShape2D& shape, const Vec2f& position, const std::vector<ConvexShape2D>& walls) {
        std::vector<BlockingPair2D> pairs;
        for (const ConvexShape2D& wall : walls)
            pairs.push_back({ shape.GetMoved(position), wall });

        return pairs;
    }

    Vec2f Move(const ConvexShape2D& shape, const Vec2f& position, const Vec2f& move, const std::vector<ConvexShape2D>& walls) {
        std::vector<BlockingPair2D> pairs = Against(shape, position, walls);

        Vec2f moved = Slide2D::GetWayOut(pairs);
        for (const Vec2f& part : Slide2D::GetPath(pairs, moved, move))
            moved += part;

        return position + moved;
    }

    float GetSmallestGap(const ConvexShape2D& shape, const Vec2f& position, const std::vector<ConvexShape2D>& walls) {
        float gap = 1000.0f;
        for (const ConvexShape2D& wall : walls)
            gap = std::min(gap, shape.GetMoved(position).GetSeparation(wall).Gap);

        return gap;
    }
}

TEST_SUITE("Slide2D") {
    TEST_CASE("Sliding along a row of tiles doesn't slow down at the seams") {
        std::vector<ConvexShape2D> row;
        for (int i = 0; i < 40; i++)
            row.push_back(Box((float)i, -1.0f, 1.0f, 1.0f));

        for (const ConvexShape2D& shape : { Feet, Square }) {
            Vec2f position(0.5f, 0.13f), move = Vec2f(2.5f, -2.5f) * Step;
            for (int i = 0; i < 600; i++) {
                Vec2f before = position;
                position = Move(shape, position, move, row);
                REQUIRE(position.X - before.X == doctest::Approx(move.X).epsilon(0.001));
            }
            CHECK(GetSmallestGap(shape, position, row) == doctest::Approx(0.005f).epsilon(0.2));
        }
    }

    TEST_CASE("A thin wall stops the fastest mover") {
        Vec2f position = Move(Feet, { -3.0f, 0.3f }, { 500.0f, 0.0f }, { Box(0.0f, -2.0f, 0.05f, 4.0f) });
        CHECK(position.X == doctest::Approx(-0.225f));
    }

    TEST_CASE("Walking into a corner stands still") {
        std::vector<ConvexShape2D> corner = { Box(1.0f, -2.0f, 1.0f, 6.0f), Box(-2.0f, 1.0f, 6.0f, 1.0f) };
        for (const ConvexShape2D& shape : { Feet, Square }) {
            Vec2f position(0.5f, 0.5f);
            for (int i = 0; i < 200; i++)
                position = Move(shape, position, Vec2f(2.5f, 2.5f) * Step, corner);

            Vec2f later = Move(shape, position, Vec2f(2.5f, 2.5f) * Step, corner);
            CHECK(Vec2f::Magnitude(later - position) < 1e-4f);
        }
    }

    TEST_CASE("Round ends slip into a doorway that a box gets stuck beside") {
        std::vector<ConvexShape2D> door = { Box(-3.0f, 0.0f, 2.7f, 1.0f), Box(0.3f, 0.0f, 2.7f, 1.0f) };
        auto walkUp = [&](const ConvexShape2D& shape) {
            Vec2f position(0.2f, -1.0f);
            for (int i = 0; i < 200; i++)
                position = Move(shape, position, Vec2f(0.0f, 3.5f) * Step, door);

            return position.Y;
        };

        CHECK(walkUp(Feet) > 1.0f);
        CHECK(walkUp(Square) < 0.0f);
    }

    TEST_CASE("Starting inside, it comes out the shortest way") {
        std::vector<ConvexShape2D> wall = { Box(1.0f, 0.0f, 2.0f, 2.0f) };
        Vec2f position = Move(Feet, { 1.1f, 0.9f }, { 0.0f, 0.0f }, wall);
        CHECK(position.X == doctest::Approx(0.775f));
        CHECK(position.Y == doctest::Approx(0.9f));
    }

    TEST_CASE("It never ends up in a wall of a random maze") {
        Random::Seed(11);
        for (int maze = 0; maze < 20; maze++) {
            std::vector<ConvexShape2D> walls;
            for (int y = 0; y < 12; y++) {
                for (int x = 0; x < 12; x++) {
                    if (x == 0 || y == 0 || x == 11 || y == 11 || Random::Float(0.0f, 1.0f) < 0.3f)
                        walls.push_back(Box((float)x, (float)y, 1.0f, 1.0f));
                }
            }

            Vec2f position = Move(Feet, { Random::Float(1.0f, 11.0f), Random::Float(1.0f, 11.0f) }, { 0.0f, 0.0f }, walls);
            if (GetSmallestGap(Feet, position, walls) < 0.0f)
                continue;

            Vec2f velocity;
            for (int i = 0; i < 200; i++) {
                if (i % 30 == 0)
                    velocity = { Random::Float(-30.0f, 30.0f), Random::Float(-30.0f, 30.0f) };

                position = Move(Feet, position, velocity * Step, walls);
                REQUIRE(GetSmallestGap(Feet, position, walls) > -1e-4f);
            }
        }
    }
}
