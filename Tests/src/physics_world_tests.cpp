#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr char Feet[] = "Feet";
    constexpr char Head[] = "Head";

    const AABB2D Everywhere = { { -1000.0f, -1000.0f }, { 1000.0f, 1000.0f } };

    Collider2D UnitBox(const char* name, const char* tag = CollisionTags::Solid) {
        return { CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, name };
    }

    Entity AddBox(const Ref<Scene>& scene, const Vec3f& position) {
        Entity entity = scene->CreateEntity("Box");
        entity.GetComponent<TransformComponent>().Translation = position;
        entity.AddComponent<ColliderComponent2D>().Add(UnitBox(Feet));

        return entity;
    }

    void CheckBounds(const Ref<Scene>& scene, const AABB2D& expected) {
        auto shapes = scene->GetPhysics().GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 1);
        CHECK(shapes[0]->Bounds.Min.X == doctest::Approx(expected.Min.X));
        CHECK(shapes[0]->Bounds.Min.Y == doctest::Approx(expected.Min.Y));
        CHECK(shapes[0]->Bounds.Max.X == doctest::Approx(expected.Max.X));
        CHECK(shapes[0]->Bounds.Max.Y == doctest::Approx(expected.Max.Y));
    }
}

TEST_SUITE("PhysicsWorld2D") {
    TEST_CASE("Shapes are where their entity is") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity box = AddBox(scene, { 5.0f, 2.0f, 0.0f });
        CheckBounds(scene, { { 5.0f, 2.0f }, { 6.0f, 3.0f } });

        auto& transform = box.GetComponent<TransformComponent>();
        transform.Translation = { -3.0f, 0.0f, 0.0f };
        CheckBounds(scene, { { -3.0f, 0.0f }, { -2.0f, 1.0f } });

        transform.Scale = { 2.0f, 3.0f, 1.0f };
        CheckBounds(scene, { { -3.0f, 0.0f }, { -1.0f, 3.0f } });

        transform.Scale = { -2.0f, 3.0f, 1.0f };
        CheckBounds(scene, { { -5.0f, 0.0f }, { -3.0f, 3.0f } });
    }

    TEST_CASE("Round shapes grow by the larger side") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity ball = scene->CreateEntity("Ball");
        ball.GetComponent<TransformComponent>().Scale = { 1.0f, -3.0f, 1.0f };
        ball.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.5f), CollisionTags::Body, Feet });

        CheckBounds(scene, { { -1.5f, -1.5f }, { 1.5f, 1.5f } });
    }

    TEST_CASE("A child's shapes go with its parent") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity parent = scene->CreateEntity("Parent");
        AddBox(scene, { 1.0f, 0.0f, 0.0f }).SetParent(parent);

        parent.GetComponent<TransformComponent>().Translation = { 10.0f, 0.0f, 0.0f };
        CheckBounds(scene, { { 11.0f, 0.0f }, { 12.0f, 1.0f } });
    }

    TEST_CASE("Only shapes near the area are found") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, { 0.0f, 0.0f, 0.0f });
        AddBox(scene, { 1.5f, 0.0f, 0.0f });
        AddBox(scene, { 90.0f, 0.0f, 0.0f });

        CHECK(scene->GetPhysics().GetShapesNear({ { 0.0f, 0.0f }, { 1.2f, 1.0f } }).size() == 1);
        CHECK(scene->GetPhysics().GetShapesNear({ { 0.0f, 0.0f }, { 1.6f, 1.0f } }).size() == 2);
    }

    TEST_CASE("Changes to a collider count, and unchanged shapes stay the same one") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        PhysicsWorld2D& physics = scene->GetPhysics();
        auto& collider = AddBox(scene, { 0.0f, 0.0f, 0.0f }).GetComponent<ColliderComponent2D>();
        uint32_t feet = physics.GetShapesNear(Everywhere)[0]->ID;

        collider.Add(UnitBox(Head, CollisionTags::Body));
        auto shapes = physics.GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[0]->ID == feet);
        CHECK(shapes[1]->Name == Head);
        CHECK(shapes[1]->Tag != shapes[0]->Tag);

        collider.SetEnabled(Feet, false);
        CHECK(physics.GetShapesNear(Everywhere).size() == 1);

        collider.SetEnabled(Feet, true);
        shapes = physics.GetShapesNear(Everywhere);
        REQUIRE(shapes.size() == 2);
        CHECK(shapes[1]->Name == Feet);
        CHECK(shapes[1]->ID != feet);
    }

    TEST_CASE("Removed entities and components are gone") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity first = AddBox(scene, { 0.0f, 0.0f, 0.0f });
        Entity second = AddBox(scene, { 5.0f, 0.0f, 0.0f });
        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 2);

        scene->RemoveEntity(first);
        second.RemoveComponent<ColliderComponent2D>();
        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).empty());
    }

    TEST_CASE("A shape with a tag nobody made meets nothing") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, { 0.0f, 0.0f, 0.0f }).GetComponent<ColliderComponent2D>().Add(UnitBox(Head, "Sollid"));

        CHECK(scene->GetPhysics().GetShapesNear(Everywhere).size() == 1);
    }
}
