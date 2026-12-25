#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    Str( Interact );

    class Interactable {
    public:
        virtual ~Interactable() = default;
    };

    class Chest : public NativeScript, public Interactable {};

    class SleepingChest : public Chest {
        void OnCreate() override { StopUpdates(); }
    };

    class Bird : public NativeScript {};

    struct Loot {
        int Gold = 0;
    };

    const CollisionShape2D InReach = CollisionShape2D::Circle({ 0.0f, 0.0f }, 3.0f);
    const CollisionShape2D Block = CollisionShape2D::Box({ -0.5f, -0.5f }, { 1.0f, 1.0f });

    struct Room {
        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());

        ~Room() { World->OnStop(); }

        Entity Add(const Vec2f& position, const CollisionShape2D& shape = Block, const char* tag = Str::Interact) {
            Entity entity = World->CreateEntity("Thing");
            entity.GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };
            entity.AddComponent<ColliderComponent2D>().Add({ shape, tag });

            return entity;
        }

        template<typename Script>
        Entity AddScripted(const Vec2f& position, const CollisionShape2D& shape = Block, const char* tag = Str::Interact) {
            Entity entity = Add(position, shape, tag);
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();

            return entity;
        }

        Entity FindNearest(const QueryFilter2D& filter = { Str::Interact }) { return World->GetPhysics().FindNearest<Interactable>(InReach, {}, filter); }
        std::vector<Entity> FindAll() { return World->GetPhysics().FindAll<Interactable>(InReach, {}, { Str::Interact }); }
    };

    struct InteractTag {
        CollisionTags Before = CollisionTags::GetCurrent();

        InteractTag() {
            CollisionTags tags;
            tags.AddTag(Str::Interact);
            CollisionTags::Use(tags);
        }

        ~InteractTag() { CollisionTags::Use(Before); }
    };
}

TEST_SUITE("Nearest entity") {
    TEST_CASE_FIXTURE(InteractTag, "By a base class of its script, closest first") {
        Room room;
        Entity farther = room.AddScripted<Chest>({ 2.5f, 0.0f });
        Entity closer = room.AddScripted<SleepingChest>({ -1.5f, 0.0f });
        room.AddScripted<Bird>({ 1.0f, 0.0f });
        room.AddScripted<Chest>({ 9.0f, 0.0f });
        room.AddScripted<Chest>({ 0.0f, 1.0f }, Block, CollisionTags::Solid);
        room.World->OnPlay();

        CHECK(room.FindNearest() == closer);
        CHECK(room.FindAll() == std::vector<Entity> { closer, farther });
        CHECK(room.FindNearest({ { Str::Interact }, closer }) == farther);
    }

    TEST_CASE_FIXTURE(InteractTag, "By a component") {
        Room room;
        room.Add({ 1.0f, 0.0f });
        Entity bag = room.Add({ 2.0f, 0.0f });
        bag.AddComponent<Loot>();

        CHECK(room.World->GetPhysics().FindNearest<Loot>(InReach, {}, { Str::Interact }) == bag);
    }

    TEST_CASE_FIXTURE(InteractTag, "Nothing in reach, or not started yet") {
        Room room;
        room.AddScripted<Chest>({ 1.0f, 0.0f });

        CHECK_FALSE(room.FindNearest().IsValid());
        CHECK(room.FindAll().empty());

        room.World->OnPlay();
        CHECK(room.FindNearest().IsValid());
        CHECK_FALSE(room.World->GetPhysics().FindNearest<Interactable>(InReach, { 20.0f, 0.0f }, { Str::Interact }).IsValid());
    }

    TEST_CASE_FIXTURE(InteractTag, "Distance is to the edge, and to the middle when inside of both") {
        Room room;

        SUBCASE("A wide gate is closer than its middle") {
            Entity gate = room.AddScripted<Chest>({ 6.0f, 0.0f }, CollisionShape2D::Box({ -5.0f, -1.0f }, { 10.0f, 2.0f }));
            Entity chest = room.AddScripted<Chest>({ 0.0f, 2.0f });
            room.World->OnPlay();

            CHECK(room.FindAll() == std::vector<Entity> { gate, chest });
        }

        SUBCASE("Inside of both") {
            Entity farther = room.AddScripted<Chest>({ 1.0f, 0.0f }, CollisionShape2D::Circle({ 0.0f, 0.0f }, 2.0f));
            Entity closer = room.AddScripted<Chest>({ 0.0f, 0.5f }, CollisionShape2D::Circle({ 0.0f, 0.0f }, 2.0f));
            room.World->OnPlay();

            CHECK(room.FindAll() == std::vector<Entity> { closer, farther });
        }
    }

    TEST_CASE_FIXTURE(InteractTag, "Several colliders find it once, with the closest one") {
        Room room;
        Entity between = room.AddScripted<Chest>({ 0.0f, 1.5f });
        Entity both = room.AddScripted<Chest>({ 2.0f, 0.0f });
        both.GetComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ -1.5f, -0.5f }, { 0.5f, 1.0f }), Str::Interact, "Handle" });
        room.World->OnPlay();

        CHECK(room.FindAll() == std::vector<Entity> { both, between });
    }

    TEST_CASE_FIXTURE(InteractTag, "A collider on a child finds the child, or else its parent") {
        Room room;
        Entity chest = room.World->CreateEntity("Chest");
        chest.AddComponent<NativeScriptComponent>().Bind<Chest>();
        Entity lid = room.Add({ 1.0f, 0.0f });
        lid.SetParent(chest);

        SUBCASE("The parent") {
            room.World->OnPlay();
            CHECK(room.FindAll() == std::vector<Entity> { chest });
        }

        SUBCASE("The child") {
            lid.AddComponent<NativeScriptComponent>().Bind<Chest>();
            room.World->OnPlay();
            CHECK(room.FindAll() == std::vector<Entity> { lid });
        }
    }
}
