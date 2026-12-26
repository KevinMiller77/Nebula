#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    class Knight : public Entity {
    public:
        Knight(Entity entity)
            : Entity(entity) {}
    };

    class Thief : public Entity {
    public:
        Thief(Entity entity)
            : Entity(entity) {}
    };

    Entity s_LastParent;

    class RememberParent : public NativeScript {
    protected:
        void OnDestroy() override { s_LastParent = GetEntity().GetParent(); }
    };

    class LeaveSparks : public NativeScript {
    protected:
        void OnDestroy() override {
            GetScene()->CreateEntity("Spark").SetParent(GetEntity());
            if (Entity parent = GetEntity().GetParent())
                GetScene()->CreateEntity("Spark").SetParent(parent);
        }
    };

    class LetGo : public NativeScript {
    protected:
        void OnDestroy() override {
            for (Entity child : std::vector<Entity>(GetEntity().GetParent().GetComponent<ChildrenComponent>().Children)) {
                if (child != GetEntity())
                    child.ClearParent();
            }
        }
    };

    size_t CountEntities(Scene& scene) {
        auto entities = scene.GetView<IdentityComponent>();
        return std::distance(entities.begin(), entities.end());
    }
}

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

    TEST_CASE("A child can shrink to nothing, and it can be mirrored") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity hero = scene->CreateEntity("Hero");
        Entity bubble = scene->CreateEntity("Bubble");
        bubble.SetParent(hero);

        auto& transform = bubble.GetComponent<TransformComponent>();
        for (const Vec3f& scale : { Vec3f(), Vec3f(0.0f, 0.0f, 1.0f), Vec3f(2.0f, 2.0f, 0.0f), Vec3f(-1.0f, 1.0f, 1.0f) }) {
            transform.Scale = scale;
            CHECK(bubble.GetWorldTransform().Scale == scale);
            CHECK(bubble.GetWorldTransform().Rotation == Vec3f());
        }

        transform.Scale = { 1.0f, 1.0f, 1.0f };
        transform.InheritScale = true;
        hero.GetComponent<TransformComponent>().Scale = { 0.0f, 0.0f, 1.0f };
        CHECK(bubble.GetWorldTransform().Scale == Vec3f(0.0f, 0.0f, 1.0f));
    }

    TEST_CASE("A child knows its parent, and the parent its children") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity();
        Entity thief = scene->CreateEntity();
        Entity sword = scene->CreateEntity();
        Entity shield = scene->CreateEntity();
        CHECK_FALSE(sword.GetParent());

        sword.SetParent(knight);
        shield.SetParent(knight);
        CHECK(sword.GetParent() == knight);
        CHECK(knight.GetComponent<ChildrenComponent>().Children == std::vector<Entity> { sword, shield });

        sword.SetParent(thief);
        CHECK(sword.GetParent() == thief);
        CHECK(knight.GetComponent<ChildrenComponent>().Children == std::vector<Entity> { shield });

        scene->RemoveEntity(shield);
        CHECK(knight.GetComponent<ChildrenComponent>().Children.empty());

        scene->RemoveEntity(thief);
        CHECK_FALSE(sword.IsValid());
        CHECK_FALSE(sword.GetParent());
    }

    TEST_CASE("A script can still find its parent while it is removed") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity();
        Entity sword = scene->CreateEntity();
        sword.SetParent(knight);
        sword.AddComponent<NativeScriptComponent>().Bind<RememberParent>();
        scene->OnPlay();

        scene->RemoveEntity(knight);
        CHECK(s_LastParent == knight);
    }

    TEST_CASE("What a script adds to a removed entity goes with it") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity spark = scene->CreateEntity("Spark");
        Entity knight = scene->CreateEntity("Knight");
        Entity torch = scene->CreateEntity("Torch");
        torch.SetParent(knight);
        for (Entity entity : { knight, torch })
            entity.AddComponent<NativeScriptComponent>().Bind<LeaveSparks>();
        scene->OnPlay();

        scene->RemoveEntity(knight);
        CHECK(CountEntities(*scene) == 1);
        CHECK(spark.IsValid());
        CHECK(scene->CreateEntity("Spark").GetName() == "Spark1");
    }

    TEST_CASE("A child that a script lets go stays when its parent is removed") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity("Knight");
        Entity shield = scene->CreateEntity("Shield");
        Entity sword = scene->CreateEntity("Sword");
        shield.SetParent(knight);
        sword.SetParent(knight);
        shield.AddComponent<NativeScriptComponent>().Bind<LetGo>();
        scene->OnPlay();

        scene->RemoveEntity(knight);
        CHECK_FALSE(shield.IsValid());
        CHECK(sword.IsValid());
        CHECK(sword.HasComponent<RootEntityComponent>());
    }

    TEST_CASE("An entity without a parent is a root again") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity();
        Entity sword = scene->CreateEntity();
        CHECK(sword.HasComponent<RootEntityComponent>());

        sword.SetParent(knight);
        CHECK_FALSE(sword.HasComponent<RootEntityComponent>());

        sword.ClearParent();
        CHECK(sword.HasComponent<RootEntityComponent>());
    }

    TEST_CASE("Entities with the same parent never have the same name") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity first = scene->CreateEntity("Pine");
        Entity second = scene->CreateEntity("Pine");
        CHECK(first.GetName() == "Pine");
        CHECK(second.GetName() == "Pine1");
        CHECK(scene->CreateEntity().GetName() == "Entity");
        CHECK(scene->CreateEntity("").GetName() == "Entity1");

        second.SetName("Oak");
        CHECK(second.GetName() == "Oak");
        second.SetName("Oak");
        CHECK(second.GetName() == "Oak");
        second.SetName("Pine");
        CHECK(second.GetName() == "Pine1");

        scene->RemoveEntity(first);
        CHECK(scene->CreateEntity("Pine").GetName() == "Pine");
    }

    TEST_CASE("A child's name only has to differ from its siblings") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity("Knight");
        Entity thief = scene->CreateEntity("Thief");

        Entity sword = scene->CreateEntity("Sword");
        sword.SetParent(knight);
        Entity other = scene->CreateEntity("Sword");
        CHECK(other.GetName() == "Sword");

        other.SetParent(thief);
        CHECK(other.GetName() == "Sword");
        other.SetParent(knight);
        CHECK(other.GetName() == "Sword1");

        Entity dropped = scene->CreateEntity("Sword");
        sword.ClearParent();
        CHECK(dropped.GetName() == "Sword");
        CHECK(sword.GetName() == "Sword1");
    }

    TEST_CASE("A name is free once its entity is removed, renamed, or has another parent") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity("Knight");
        Entity sword = scene->CreateEntity("Sword");
        sword.SetParent(knight);
        CHECK(scene->CreateEntity("Sword").GetName() == "Sword");

        Entity shield = scene->CreateEntity("Shield");
        shield.SetParent(knight);
        shield.SetName("Sword");
        CHECK(shield.GetName() == "Sword1");

        sword.SetName("Bow");
        shield.SetName("Sword");
        CHECK(shield.GetName() == "Sword");

        scene->RemoveEntity(sword);
        shield.SetName("Bow");
        CHECK(shield.GetName() == "Bow");

        scene->RemoveEntity(knight);
        CHECK(scene->CreateEntity("Knight").GetName() == "Knight");
        CHECK(scene->CreateEntity("Bow").GetName() == "Bow");
    }

    TEST_CASE("An entity knows which class made it") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        Entity knight = scene->CreateEntity<Knight>("Knight");
        CHECK(knight.Is<Knight>());
        CHECK_FALSE(knight.Is<Thief>());

        Entity plain = scene->CreateEntity("Knight");
        CHECK_FALSE(plain.Is<Knight>());

        scene->RemoveEntity(knight);
        CHECK_FALSE(knight.Is<Knight>());
    }
}
