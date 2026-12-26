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

    TEST_CASE("A normalized vector is one long") {
        CHECK(Vec2f::Normalize({ 3.0f, 4.0f }) == Vec2f(0.6f, 0.8f));
        CHECK(Vec3f::Normalize({ 2.0f, 3.0f, -6.0f }) == Vec3f(2.0f / 7.0f, 3.0f / 7.0f, -6.0f / 7.0f));
        CHECK(Vec4f::Normalize({ 2.0f, 4.0f, 5.0f, -6.0f }) == Vec4f(2.0f / 9.0f, 4.0f / 9.0f, 5.0f / 9.0f, -6.0f / 9.0f));
    }

    TEST_CASE("Normalizing zero gives zero") {
        CHECK(Vec2f::Normalize({ 0.0f, 0.0f }) == Vec2f());
        CHECK(Vec3f::Normalize({ 0.0f, 0.0f, 0.0f }) == Vec3f());
        CHECK(Vec4f::Normalize({ 0.0f, 0.0f, 0.0f, 0.0f }) == Vec4f());

        const float tooShortToMeasure = 1e-30f;
        Vec2f two(tooShortToMeasure, 0.0f);
        Vec3f three(0.0f, tooShortToMeasure, 0.0f);
        Vec4f four(0.0f, 0.0f, tooShortToMeasure, 0.0f);

        CHECK(two.Normalize() == Vec2f());
        CHECK(three.Normalize() == Vec3f());
        CHECK(four.Normalize() == Vec4f());

        CHECK(two == Vec2f());
        CHECK(three == Vec3f());
        CHECK(four == Vec4f());
    }

    TEST_CASE("The angle to a zero vector is zero") {
        CHECK(Vec2f(1.0f, 0.0f).AngleBetween({ 0.0f, 0.0f }) == 0.0f);
        CHECK(Vec3f(1.0f, 0.0f, 0.0f).AngleBetween({ 0.0f, 0.0f, 0.0f }) == 0.0f);
        CHECK(Vec4f(1.0f, 0.0f, 0.0f, 0.0f).AngleBetween({ 0.0f, 0.0f, 0.0f, 0.0f }) == 0.0f);
        CHECK(Vec2f(1.0f, 0.0f).AngleBetween({ 0.0f, 2.0f }) == doctest::Approx(MATH_PI / 2.0f));
    }

    TEST_CASE("Turning around an axis of zero turns nothing") {
        CheckSame(Mat4f::rotation(0.7f, Vec3f()), Mat4f(1.0f));
        CheckSame(Mat4f::rotation(0.7f, Vec3f()), Quat(Vec3f(), 0.7f).AsMat4f());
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

    TEST_CASE("The matrix stays the same with a scale of zero or a mirror") {
        const float quarter = MATH_PI / 2.0f;
        const Vec3f turns[] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.5f }, { 0.3f, 0.4f, 1.1f }, { quarter, 0.0f, 0.0f }, { 0.0f, quarter, 0.0f } };
        const float scales[] = { -1.0f, 0.0f, 2.0f };

        for (const Vec3f& turn : turns)
            for (float x : scales)
                for (float y : scales)
                    for (float z : scales) {
                        CAPTURE(x);
                        CAPTURE(y);
                        CAPTURE(z);
                        TransformComponent before({ 1.0f, -2.0f, 3.0f });
                        before.Rotation = turn;
                        before.Scale = { x, y, z };

                        TransformComponent after;
                        REQUIRE(after.SetTransformation(before.GetTransformation()));
                        CheckSame(after.GetTransformation(), before.GetTransformation());
                    }
    }

    TEST_CASE("In 2D, a mirror on X or a zero on X or Y comes back as it was written") {
        const Vec3f scales[] = { { -1.0f, 1.0f, 1.0f }, { -1.0f, 1.0f, 0.0f }, { 0.0f, 2.0f, 1.0f }, { 2.0f, 0.0f, 1.0f }, { 0.0f, 2.0f, 0.0f }, { 2.0f, 0.0f, 0.0f } };

        for (const Vec3f& scale : scales)
            for (float turn : { 0.0f, 1.0f, 2.5f }) {
                CAPTURE(turn);
                TransformComponent before;
                before.Rotation.Z = turn;
                before.Scale = scale;

                TransformComponent after;
                REQUIRE(after.SetTransformation(before.GetTransformation()));
                CheckSame(after.Scale, before.Scale);
                CheckSame(after.Rotation, before.Rotation);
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
