#include <doctest/doctest.h>

#include <Scene/SceneCamera.h>

using namespace Thane;

TEST_SUITE("Scene camera") {
    TEST_CASE("Its corner is rounded to a whole pixel") {
        SceneCamera camera;
        camera.SetOrthographic(10.0f, -1.0f, 1.0f);

        SUBCASE("Even size") {
            camera.SetViewportSize(200, 100);
            CHECK(camera.RoundToPixels({ 1.04f, -2.06f }).X == doctest::Approx(1.0f));
            CHECK(camera.RoundToPixels({ 1.04f, -2.06f }).Y == doctest::Approx(-2.1f));
        }

        SUBCASE("Odd size: the middle is half a pixel off") {
            camera.SetViewportSize(201, 100);
            CHECK(camera.RoundToPixels({ 0.04f, 0.0f }).X == doctest::Approx(0.05f));
        }
    }

    TEST_CASE("Without a fixed view size nothing is rounded") {
        SceneCamera camera;
        CHECK(camera.RoundToPixels({ 1.04f, 2.06f }) == Vec2f(1.04f, 2.06f));

        camera.SetViewportSize(200, 100);
        camera.SetPerspective(60.0f, 0.1f, 100.0f);
        CHECK(camera.RoundToPixels({ 1.04f, 2.06f }) == Vec2f(1.04f, 2.06f));
    }
}
