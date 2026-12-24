#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    StrKey( Feet );

    constexpr float Step = 1.0f / 60.0f;

    Entity AddBox(const Ref<Scene>& scene, const std::string& name, float x, const char* tag) {
        Entity entity = scene->CreateEntity(name);
        entity.GetComponent<TransformComponent>().Translation = { x, 0.0f, 0.0f };
        entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, StrKey::Feet });

        return entity;
    }

    Entity AddMover(const Ref<Scene>& scene, float x, const char* tag = CollisionTags::Body) {
        Entity mover = AddBox(scene, "Mover", x, tag);
        mover.AddComponent<MoverComponent2D>();

        return mover;
    }

    Ref<Scene> NewPlayingScene() {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->OnPlay();

        return scene;
    }

    std::vector<Contact2D> StepAndGetTouching(const Ref<Scene>& scene, Entity entity) {
        scene->OnFixedUpdateRuntime(Step);
        return scene->GetPhysics().GetTouching(entity);
    }
}

TEST_SUITE("Touching") {
    TEST_CASE("A contact tells exactly what was hit") {
        class Tree : public Entity {
        public:
            Tree(Entity entity)
                : Entity(entity) {
                AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), CollisionTags::Solid, "Trunk" });
            }
        };

        Ref<Scene> scene = NewPlayingScene();
        scene->CreateEntity<Tree>("Pine").GetComponent<TransformComponent>().Translation.X = 50.0f;
        scene->CreateEntity<Tree>("Pine").GetComponent<TransformComponent>().Translation.X = 1.5f;
        Entity mover = AddMover(scene, 0.0f);
        mover.GetComponent<MoverComponent2D>().Velocity = { 60.0f, 0.0f };

        auto touching = StepAndGetTouching(scene, mover);
        REQUIRE(touching.size() == 1);
        CHECK(touching[0].Other.Is<Tree>());
        CHECK(touching[0].Other.GetName() == "Pine1");
        CHECK(touching[0].OtherCollider == "Trunk");
        CHECK(touching[0].OwnCollider == StrKey::Feet);
    }

    TEST_CASE("A mover goes at its velocity while playing") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity mover = AddMover(scene, 0.0f);
        mover.GetComponent<MoverComponent2D>().Velocity = { 6.0f, -3.0f };

        scene->OnFixedUpdateRuntime(0.5f);
        CHECK(mover.GetComponent<TransformComponent>().Translation.X == 0.0f);

        scene->OnPlay();
        scene->OnFixedUpdateRuntime(0.5f);
        CHECK(mover.GetComponent<TransformComponent>().Translation.X == doctest::Approx(3.0f));
        CHECK(mover.GetComponent<TransformComponent>().Translation.Y == doctest::Approx(-1.5f));
    }

    TEST_CASE("Both sides know who they touch") {
        Ref<Scene> scene = NewPlayingScene();
        Entity mover = AddMover(scene, 0.0f);
        Entity area = AddBox(scene, "Area", 0.9f, CollisionTags::Trigger);
        mover.GetComponent<MoverComponent2D>().Velocity = { 0.6f, 0.0f };

        auto touching = StepAndGetTouching(scene, mover);
        REQUIRE(touching.size() == 1);
        CHECK(touching[0].Other == area);
        CHECK(touching[0].OtherPart == area);
        CHECK(touching[0].OwnTag == CollisionTags::Body);
        CHECK(touching[0].OtherTag == CollisionTags::Trigger);
        CHECK(touching[0].Direction.X == doctest::Approx(-1.0f));
        CHECK(touching[0].Speed == doctest::Approx(0.6f));

        touching = scene->GetPhysics().GetTouching(area);
        REQUIRE(touching.size() == 1);
        CHECK(touching[0].Other == mover);
        CHECK(touching[0].OwnTag == CollisionTags::Trigger);
        CHECK(touching[0].Direction.X == doctest::Approx(1.0f));
    }

    TEST_CASE("Blocking shapes touch from a small gap, and let go a little later") {
        Ref<Scene> scene = NewPlayingScene();
        Entity mover = AddMover(scene, 0.0f);
        AddBox(scene, "Wall", 1.015f, CollisionTags::Solid);
        CHECK(StepAndGetTouching(scene, mover).empty());

        auto& position = mover.GetComponent<TransformComponent>().Translation;
        position.X = 0.007f;
        CHECK(StepAndGetTouching(scene, mover).size() == 1);

        position.X = 0.0f;
        CHECK(StepAndGetTouching(scene, mover).size() == 1);

        position.X = -0.01f;
        CHECK(StepAndGetTouching(scene, mover).empty());
    }

    TEST_CASE("The tag table decides who touches") {
        Ref<Scene> scene = NewPlayingScene();
        AddBox(scene, "Wall", 0.5f, CollisionTags::Solid);
        AddBox(scene, "Body", 0.5f, CollisionTags::Body);
        CHECK(StepAndGetTouching(scene, AddMover(scene, 0.0f, CollisionTags::Trigger)).size() == 1);
    }

    TEST_CASE("Things that stand still are never compared") {
        Ref<Scene> scene = NewPlayingScene();
        Entity body = AddBox(scene, "Body", 0.0f, CollisionTags::Body);
        AddBox(scene, "Wall", 0.5f, CollisionTags::Solid);

        CHECK(StepAndGetTouching(scene, body).empty());
    }

    TEST_CASE("Two movers touch once") {
        Ref<Scene> scene = NewPlayingScene();
        Entity first = AddMover(scene, 0.0f);
        Entity second = AddMover(scene, 0.5f);

        CHECK(StepAndGetTouching(scene, first).size() == 1);
        CHECK(scene->GetPhysics().GetTouching(second).size() == 1);
    }

    TEST_CASE("A child's shape belongs to the mover above it") {
        Ref<Scene> scene = NewPlayingScene();
        Entity mover = AddMover(scene, 0.0f);
        Entity sword = AddBox(scene, "Sword", 0.5f, CollisionTags::Body);
        sword.SetParent(mover);
        Entity wall = AddBox(scene, "Wall", 1.2f, CollisionTags::Solid);

        auto touching = StepAndGetTouching(scene, wall);
        REQUIRE(touching.size() == 1);
        CHECK(touching[0].Other == mover);
        CHECK(touching[0].OtherPart == sword);

        CHECK(scene->GetPhysics().GetTouching(sword).size() == 1);
        CHECK(scene->GetPhysics().GetTouching(mover).size() == 1);

        scene->RemoveEntity(sword);
        CHECK(scene->GetPhysics().GetTouching(wall).empty());
    }

    TEST_CASE("A mover with a parent stays where its parent takes it") {
        Ref<Scene> scene = NewPlayingScene();
        Entity mover = AddMover(scene, 0.0f);
        mover.GetComponent<MoverComponent2D>().Velocity = { 60.0f, 0.0f };
        mover.SetParent(scene->CreateEntity("Cart"));

        scene->OnFixedUpdateRuntime(Step);
        CHECK(mover.GetComponent<TransformComponent>().Translation.X == 0.0f);
    }
}
