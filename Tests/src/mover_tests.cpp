#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr char Feet[] = "Feet";

    constexpr float Step = 1.0f / 60.0f;

    struct Field {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());

        Field() { Area->OnPlay(); }

        Entity AddBox(float x, const char* tag) {
            Entity entity = Area->CreateEntity("Box");
            entity.GetComponent<TransformComponent>().Translation = { x, 0.0f, 0.0f };
            entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, Feet });

            return entity;
        }

        Entity AddMover(float x, const Vec2f& velocity) {
            Entity mover = AddBox(x, CollisionTags::Body);
            mover.AddComponent<MoverComponent2D>().Velocity = velocity;

            return mover;
        }

        void Run(int steps) {
            for (int i = 0; i < steps; i++)
                Area->OnFixedUpdateRuntime(Step);
        }

        float GetX(Entity entity) { return entity.GetComponent<TransformComponent>().Translation.X; }
        size_t CountTouching(Entity entity) { return Area->GetPhysics().GetTouching(entity).size(); }
    };
}

TEST_SUITE("Movers") {
    TEST_CASE("A wall stops a mover, and it keeps touching") {
        Field field;
        Entity mover = field.AddMover(0.0f, { 3.0f, 0.0f });
        Entity wall = field.AddBox(2.0f, CollisionTags::Solid);

        field.Run(60);
        CHECK(field.GetX(mover) == doctest::Approx(0.995f));
        for (int i = 0; i < 30; i++) {
            field.Run(1);
            CHECK(field.CountTouching(wall) == 1);
        }
        CHECK(field.GetX(wall) == 2.0f);
    }

    TEST_CASE("An area doesn't stop it, and neither does what ignores it") {
        Field field;
        field.AddBox(2.0f, CollisionTags::Trigger);
        Entity mover = field.AddMover(0.0f, { 3.0f, 0.0f });

        field.Run(60);
        CHECK(field.GetX(mover) == doctest::Approx(3.0f));
    }

    TEST_CASE("Two movers stop each other") {
        Field field;
        Entity left = field.AddMover(0.0f, { 3.0f, 0.0f });
        Entity right = field.AddMover(4.0f, { -3.0f, 0.0f });

        field.Run(120);
        CHECK(field.GetX(right) - field.GetX(left) >= 1.0f);
        CHECK(field.GetX(right) - field.GetX(left) < 1.01f);
        CHECK(field.CountTouching(left) == 1);
    }

    TEST_CASE("Shapes on children stop it too") {
        Field field;
        Entity mover = field.AddMover(0.0f, { 3.0f, 0.0f });
        field.AddBox(0.5f, CollisionTags::Body).SetParent(mover);
        field.AddBox(3.0f, CollisionTags::Solid);

        field.Run(60);
        CHECK(field.GetX(mover) == doctest::Approx(1.495f));
    }

    TEST_CASE("A wall that is moved into it pushes it aside") {
        Field field;
        Entity mover = field.AddMover(0.0f, { 0.0f, 0.0f });
        Entity gate = field.AddBox(3.0f, CollisionTags::Solid);
        field.Run(1);
        CHECK(field.GetX(mover) == 0.0f);

        gate.GetComponent<TransformComponent>().Translation.X = 0.8f;
        field.Run(1);
        CHECK(field.GetX(mover) == doctest::Approx(-0.205f));
    }

    TEST_CASE("A mover without a shape goes through everything") {
        Field field;
        Entity ghost = field.Area->CreateEntity("Ghost");
        ghost.AddComponent<MoverComponent2D>().Velocity = { 6.0f, 0.0f };
        field.AddBox(1.0f, CollisionTags::Solid);

        field.Run(60);
        CHECK(field.GetX(ghost) == doctest::Approx(6.0f));
    }

    TEST_CASE("Something a script moves every step still collides where it is") {
        Field field;
        Entity cart = field.AddBox(0.0f, CollisionTags::Solid);
        Entity mover = field.AddMover(8.0f, { 0.0f, 0.0f });
        for (int i = 0; i < 70; i++) {
            cart.GetComponent<TransformComponent>().Translation.X += 0.1f;
            field.Run(1);
        }

        CHECK(field.GetX(mover) == doctest::Approx(8.005f));
        CHECK(field.CountTouching(mover) == 1);
    }

    TEST_CASE("The same input gives the same way") {
        auto walk = [] {
            Field field;
            for (int i = 0; i < 10; i++)
                field.AddMover((float)i * 0.7f, { i % 2 == 0 ? 2.0f : -2.0f, (float)i * 0.1f });
            Entity last = field.AddMover(9.0f, { -4.0f, 0.3f });
            field.Run(120);

            return last.GetComponent<TransformComponent>().Translation;
        };

        Vec3f first = walk(), second = walk();
        CHECK(first.X == second.X);
        CHECK(first.Y == second.Y);
    }

    TEST_CASE("Between two steps it is drawn between two places") {
        Field field;
        Entity mover = field.AddMover(0.0f, { 60.0f, 0.0f });
        Entity hat = field.AddBox(0.5f, CollisionTags::Trigger);
        hat.SetParent(mover);
        field.Run(2);

        PhysicsWorld2D& physics = field.Area->GetPhysics();
        physics.BeginFrame(Step, 0.25f);
        CHECK(mover.GetDrawnTransform().Translation.X == doctest::Approx(1.25f));
        CHECK(hat.GetDrawnTransform().Translation.X == doctest::Approx(1.75f));
        CHECK(field.GetX(mover) == doctest::Approx(2.0f));

        SUBCASE("A teleport isn't drawn as a slide") {
            mover.GetComponent<TransformComponent>().Translation.X = 50.0f;
            CHECK(mover.GetDrawnTransform().Translation.X == 50.0f);

            field.Run(1);
            physics.BeginFrame(Step, 0.0f);
            CHECK(mover.GetDrawnTransform().Translation.X == 50.0f);
        }

        SUBCASE("When the steps stop, it is drawn where it is") {
            physics.BeginFrame(Step * 0.5f, 0.75f);
            CHECK(mover.GetDrawnTransform().Translation.X == doctest::Approx(1.75f));

            physics.BeginFrame(Step, 0.25f);
            CHECK(mover.GetDrawnTransform().Translation.X == doctest::Approx(2.0f));
        }
    }
}
