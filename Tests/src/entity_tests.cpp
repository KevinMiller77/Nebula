#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

TEST_SUITE("Entity") {
    TEST_CASE("A child's world transform includes every parent") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity grandparent = scene->CreateEntity();
        Entity parent = scene->CreateEntity();
        Entity child = scene->CreateEntity();
        child.SetParent(parent);
        parent.SetParent(grandparent);

        auto& top = grandparent.GetComponent<TransformComponent>();
        top.Translation = { 10.0f, 0.0f, 0.0f };
        top.Rotation.Z = MATH_PI / 2.0f;
        top.Scale = { 3.0f, 3.0f, 1.0f };
        parent.GetComponent<TransformComponent>().Translation = { 2.0f, 0.0f, 0.0f };
        child.GetComponent<TransformComponent>().Translation = { 0.0f, 1.0f, 0.0f };

        TransformComponent world = child.GetWorldTransform();
        CHECK(world.Translation.X == doctest::Approx(9.0f));
        CHECK(world.Translation.Y == doctest::Approx(2.0f));
        CHECK(world.Rotation.Z == doctest::Approx(MATH_PI / 2.0f));
        CHECK(world.Scale.X == doctest::Approx(1.0f));

        parent.GetComponent<TransformComponent>().InheritScale = true;
        CHECK(child.GetWorldTransform().Translation.Y == doctest::Approx(6.0f));

        child.ClearParent();
        CHECK(child.GetWorldTransform().Translation.Y == 1.0f);
        CHECK_FALSE(child.GetParent());
    }
}
