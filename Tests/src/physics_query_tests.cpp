#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr char Feet[]  = "Feet";
    constexpr char Water[] = "Water";

    Entity AddBox(const Ref<Scene>& scene, const std::string& name, const Vec2f& corner, const char* tag = CollisionTags::Solid) {
        Entity entity = scene->CreateEntity(name);
        entity.GetComponent<TransformComponent>().Translation = { corner.X, corner.Y, 0.0f };
        entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, Feet });

        return entity;
    }

    const CollisionShape2D Ball = CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.5f);
}

TEST_SUITE("Physics queries") {
    TEST_CASE("A ray finds the first thing on its way") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, "far", { 5.0f, 0.0f });
        Entity closer = AddBox(scene, "near", { 2.0f, 0.0f });

        auto hit = scene->GetPhysics().Raycast({ 0.0f, 0.5f }, { 10.0f, 0.5f }, { CollisionTags::Solid });
        REQUIRE(hit);
        CHECK(hit->Owner == closer);
        CHECK(hit->Collider == Feet);
        CHECK(hit->Tag == CollisionTags::Solid);
        CHECK(hit->Distance == doctest::Approx(2.0f));
        CHECK(hit->Point.X == doctest::Approx(2.0f));
        CHECK(hit->Point.Y == doctest::Approx(0.5f));
        CHECK(hit->Direction.X == doctest::Approx(-1.0f));

        CHECK_FALSE(scene->GetPhysics().Raycast({ 0.0f, 0.5f }, { 1.9f, 0.5f }, { CollisionTags::Solid }));
        CHECK_FALSE(scene->GetPhysics().Raycast({ 0.0f, 1.5f }, { 10.0f, 1.5f }, { CollisionTags::Solid }));
    }

    TEST_CASE("A ray can find everything, nearest first") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity farther = AddBox(scene, "far", { 5.0f, 0.0f });
        Entity closer = AddBox(scene, "near", { 2.0f, 0.0f });
        Entity inside = AddBox(scene, "inside", { -0.5f, 0.0f });

        auto hits = scene->GetPhysics().RaycastAll({ 0.0f, 0.5f }, { 10.0f, 0.5f }, {});
        REQUIRE(hits.size() == 3);
        CHECK(hits[0].Owner == inside);
        CHECK(hits[0].Distance == 0.0f);
        CHECK(hits[1].Owner == closer);
        CHECK(hits[2].Owner == farther);
    }

    TEST_CASE("The filter picks tags and leaves one entity out") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity body = AddBox(scene, "body", { 2.0f, 0.0f }, CollisionTags::Body);
        Entity shield = AddBox(scene, "shield", { -1.0f, 0.0f }, CollisionTags::Solid);
        shield.SetParent(body);
        Entity wall = AddBox(scene, "wall", { 5.0f, 0.0f });

        Vec2f from(0.0f, 0.5f), to(10.0f, 0.5f);
        PhysicsWorld2D& physics = scene->GetPhysics();
        CHECK(physics.Raycast(from, to, {})->Part == shield);
        CHECK(physics.Raycast(from, to, { CollisionTags::Body })->Owner == body);
        CHECK(physics.Raycast(from, to, { { CollisionTags::Solid, CollisionTags::Body }, body })->Owner == wall);
        CHECK_FALSE(physics.Raycast(from, to, { Water }));
    }

    TEST_CASE("A shape is stopped by what a ray would miss") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, "wall", { 2.0f, 0.3f });

        Vec2f from(0.0f, 0.0f), to(10.0f, 0.0f);
        CHECK_FALSE(scene->GetPhysics().Raycast(from, to, {}));

        auto hit = scene->GetPhysics().CastShape(Ball, from, to, {});
        REQUIRE(hit);
        CHECK(hit->Distance == doctest::Approx(1.6f));
        CHECK(hit->Point.X == doctest::Approx(2.0f));
        CHECK(hit->Point.Y == doctest::Approx(0.3f));
    }

    TEST_CASE("Everything inside a shape") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        AddBox(scene, "one", { 0.2f, 0.0f });
        AddBox(scene, "two", { -1.2f, 0.0f });
        AddBox(scene, "corner", { 0.4f, 0.4f });
        AddBox(scene, "away", { 3.0f, 0.0f });

        CHECK(scene->GetPhysics().Overlap(Ball, { 0.0f, 0.0f }, {}).size() == 2);
        CHECK(scene->GetPhysics().Overlap(Ball, { 3.5f, 0.5f }, {}).size() == 1);
        CHECK(scene->GetPhysics().Overlap(Ball, { 9.0f, 0.0f }, {}).empty());
    }

    TEST_CASE("Queries see where things are right now") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity wall = AddBox(scene, "wall", { 2.0f, 0.0f });
        CHECK(scene->GetPhysics().Raycast({ 0.0f, 0.5f }, { 3.0f, 0.5f }, {}));

        wall.GetComponent<TransformComponent>().Translation.Y = 5.0f;
        CHECK_FALSE(scene->GetPhysics().Raycast({ 0.0f, 0.5f }, { 3.0f, 0.5f }, {}));
    }

    TEST_CASE("A shape fits when nothing that blocks it is in the way") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity hero = AddBox(scene, "hero", { 0.0f, 0.0f }, CollisionTags::Body);
        AddBox(scene, "roof", { 0.0f, 1.5f });
        AddBox(scene, "area", { 0.0f, 0.0f }, CollisionTags::Trigger);

        auto standing = [](float height) { return CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, height }); };
        CHECK(scene->GetPhysics().Fits(hero, standing(1.4f), CollisionTags::Body));
        CHECK_FALSE(scene->GetPhysics().Fits(hero, standing(1.6f), CollisionTags::Body));
    }
}
