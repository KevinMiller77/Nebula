#include <doctest/doctest.h>

#include <algorithm>

#include <Scene/CameraShake.h>

using namespace Thane;

namespace {
    constexpr float Frame = 0.01f;

    float GetFurthest(CameraShake& shake, int frames) {
        float furthest = 0.0f;
        for (int i = 0; i < frames; i++) {
            shake.Update(Frame);
            furthest = std::max(furthest, Vec2f::Magnitude(shake.GetOffset()));
        }

        return furthest;
    }
}

TEST_SUITE("Camera shake") {
    TEST_CASE("It starts and ends in the middle, and fades out") {
        CameraShake shake;
        CHECK(shake.GetOffset() == Vec2f());

        shake.Start(2.0f, 1.0f);
        CHECK(shake.GetOffset() == Vec2f());

        float early = GetFurthest(shake, 50), late = GetFurthest(shake, 49);
        CHECK(early > 1.0f);
        CHECK(early <= 2.0f);
        CHECK(late > 0.0f);
        CHECK(late <= 1.0f);

        shake.Update(Frame * 2.0f);
        CHECK(shake.GetOffset() == Vec2f());
    }

    TEST_CASE("Two at once don't add up, and the weaker one shows when it is the stronger one") {
        CameraShake shake;
        shake.Start(1.0f, 0.1f);
        shake.Start(0.2f, 10.0f);

        CHECK(GetFurthest(shake, 9) <= 1.0f);
        float after = GetFurthest(shake, 50);
        CHECK(after > 0.1f);
        CHECK(after <= 0.2f);
    }

    TEST_CASE("It never jumps") {
        CameraShake shake;
        shake.Start(1.0f, 1.0f, 10.0f);

        Vec2f last;
        for (int i = 0; i < 100; i++) {
            shake.Update(Frame);
            CHECK(Vec2f::Magnitude(shake.GetOffset() - last) < 0.4f);
            last = shake.GetOffset();
        }
    }

    TEST_CASE("It can be stopped, and one without time does nothing") {
        CameraShake shake;
        shake.Start(1.0f, 1.0f);
        shake.Update(Frame);
        shake.Stop();
        CHECK(shake.GetOffset() == Vec2f());

        shake.Start(1.0f, 0.0f);
        shake.Update(0.0f);
        CHECK(shake.GetOffset() == Vec2f());
    }
}
