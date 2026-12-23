#include <doctest/doctest.h>

#include <Scene/Components.h>

using namespace Thane;

namespace {
    void CheckSame(const Vec3f& a, const Vec3f& b) {
        CHECK(a.X == doctest::Approx(b.X).epsilon(0.001));
        CHECK(a.Y == doctest::Approx(b.Y).epsilon(0.001));
        CHECK(a.Z == doctest::Approx(b.Z).epsilon(0.001));
    }

    void CheckSame(const Mat4f& a, const Mat4f& b) {
        for (int i = 0; i < 16; i++) {
            CAPTURE(i);
            CHECK(a.elements[i] == doctest::Approx(b.elements[i]).epsilon(0.001));
        }
    }

    Vec3f Moved(const Mat4f& matrix, const Vec3f& point) {
        Vec4f result = matrix * Vec4f(point.X, point.Y, point.Z, 1.0f);
        return Vec3f(result.X, result.Y, result.Z) * (1.0f / result.W);
    }
}

TEST_SUITE("Math") {
    TEST_CASE("Matrices are no bigger than their numbers") {
        CHECK(sizeof(Mat4f) == 16 * sizeof(float));
        CHECK(sizeof(Mat3f) == 9 * sizeof(float));
    }

    TEST_CASE("Transpose swaps rows and columns") {
        Mat4f matrix;
        for (int i = 0; i < 16; i++)
            matrix.elements[i] = (float)i;

        Mat4f swapped = matrix.transpose();
        for (int row = 0; row < 4; row++)
            for (int column = 0; column < 4; column++)
                CHECK(swapped[row][column] == matrix[column][row]);
    }

    TEST_CASE("Mat3 subtracts and multiplies") {
        Mat3f two(2.0f), three(3.0f);
        CHECK((three - two)[1][1] == 1.0f);
        CHECK((three * two)[1][1] == 6.0f);
    }

    TEST_CASE("A matrix moves a point the way its transform says") {
        CheckSame(Moved(Mat4f::translation({ 1.0f, 2.0f, 3.0f }), { 1.0f, 0.0f, 0.0f }), { 2.0f, 2.0f, 3.0f });

        TransformComponent transform({ 5.0f, 0.0f, 0.0f });
        transform.Rotation.Z = MATH_PI / 2.0f;
        transform.Scale = { 2.0f, 2.0f, 2.0f };
        CheckSame(Moved(transform.GetTransformation(), { 1.0f, 0.0f, 0.0f }), { 5.0f, 2.0f, 0.0f });
    }

    TEST_CASE("Matrices and quaternions turn the same way") {
        for (Vec3f axis : { Vec3f(1, 0, 0), Vec3f(0, 1, 0), Vec3f(0, 0, 1) }) {
            Quat turn(axis, 0.7f);
            CheckSame(Mat4f::rotation(0.7f, axis), turn.AsMat4f());
            CheckSame(Moved(turn.AsMat4f(), { 1.0f, 2.0f, 3.0f }), turn.Rotate({ 1.0f, 2.0f, 3.0f }));
        }

        Vec3f angles(0.3f, -0.4f, 1.2f);
        CheckSame(Mat4f::rotation(angles), Quat(angles).AsMat4f());
    }

    TEST_CASE("The directions of an unturned quaternion are the axes") {
        Quat none(Vec3f(0.0f));
        CheckSame(none.GetRightVec(), { 1.0f, 0.0f, 0.0f });
        CheckSame(none.GetUpVec(), { 0.0f, 1.0f, 0.0f });
        CheckSame(none.GetForwardVec(), { 0.0f, 0.0f, -1.0f });
    }

    TEST_CASE("A transform survives a trip through its matrix") {
        for (float y : { 0.0f, 0.4f, MATH_PI / 2.0f, -MATH_PI / 2.0f }) {
            CAPTURE(y);
            TransformComponent before({ 1.0f, -2.0f, 3.0f });
            before.Rotation = { 0.3f, y, 1.1f };
            before.Scale = { 1.0f, 2.0f, 0.5f };

            TransformComponent after;
            REQUIRE(after.SetTransformation(before.GetTransformation()));
            CheckSame(after.Translation, before.Translation);
            CheckSame(after.Scale, before.Scale);
            CheckSame(after.GetTransformation(), before.GetTransformation());
        }
    }

    TEST_CASE("Projections put their edges at the edges of the screen") {
        Mat4f window = Mat4f::orthographic(0.0f, 800.0f, 600.0f, 0.0f, 1.0f, 11.0f);
        CheckSame(Moved(window, { 0.0f, 0.0f, -1.0f }), { -1.0f, -1.0f, -1.0f });
        CheckSame(Moved(window, { 800.0f, 600.0f, -11.0f }), { 1.0f, 1.0f, 1.0f });

        Mat4f view = Mat4f::perspective(90.0f, 2.0f, 1.0f, 100.0f);
        CheckSame(Moved(view, { 20.0f, 10.0f, -10.0f }), { 1.0f, 1.0f, Moved(view, { 0.0f, 0.0f, -10.0f }).Z });
        CheckSame(Moved(view, { 0.0f, 0.0f, -1.0f }), { 0.0f, 0.0f, -1.0f });
        CheckSame(Moved(view, { 0.0f, 0.0f, -100.0f }), { 0.0f, 0.0f, 1.0f });
    }
}
