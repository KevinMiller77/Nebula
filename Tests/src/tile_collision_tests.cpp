#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr float Step = 1.0f / 60.0f;

    constexpr int32_t Floor = 0;
    constexpr int32_t Wall  = 1;
    constexpr int32_t Slope = 2;
    constexpr int32_t Plate = 3;
    constexpr int32_t Plank = 4;

    Collider2D FullTile(const char* tag) {
        return { CollisionShape2D::Box({ 0.0f, 0.0f }, { 16.0f, 16.0f }), tag };
    }

    Ref<TileMap> NewMap(uint32_t width, uint32_t height) {
        Ref<TileSet> tiles = CreateRef<TileSet>(Ref<TextureAsset>(), 16, 16);
        tiles->AddCollider(Wall, FullTile(CollisionTags::Solid));
        tiles->AddCollider(Slope, { CollisionShape2D::Polygon({ { 0.0f, 0.0f }, { 16.0f, 0.0f }, { 16.0f, 16.0f } }), CollisionTags::Solid });
        tiles->AddCollider(Plate, FullTile(CollisionTags::Trigger));

        Ref<TileMap> map = CreateRef<TileMap>(tiles, width, height, 1.0f);
        map->AddLayer("Ground", Floor);
        map->AddLayer("Walls");

        return map;
    }

    struct Room {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());
        Ref<TileMap> Map = NewMap(10, 10);
        Entity Ground = Area->CreateEntity("Ground");

        Room() {
            Ground.GetComponent<TransformComponent>().Translation = { 0.0f, 10.0f, 0.0f };
            Ground.AddComponent<TileMapComponent>(AssetRef<TileMap>(Map));
            Ground.AddComponent<TileMapColliderComponent>();
        }

        bool IsSolid(float x, float y) {
            return !Area->GetPhysics().Overlap(CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.01f), { x, y }, { CollisionTags::Solid }).empty();
        }
    };
}

TEST_SUITE("Tile collision") {
    TEST_CASE("A tile collides where it is drawn, and at once when it changes") {
        Room room;
        CHECK_FALSE(room.IsSolid(3.5f, 7.5f));

        room.Map->SetTile(1, 3, 2, Wall);
        CHECK(room.IsSolid(3.5f, 7.5f));
        CHECK(room.IsSolid(3.05f, 7.95f));
        CHECK_FALSE(room.IsSolid(2.9f, 7.5f));
        CHECK_FALSE(room.IsSolid(3.5f, 8.1f));

        room.Map->SetTile(1, 3, 2, Slope);
        CHECK(room.IsSolid(3.8f, 7.5f));
        CHECK_FALSE(room.IsSolid(3.2f, 7.5f));

        room.Map->SetTile(1, 3, 2, TileMap::Empty);
        CHECK_FALSE(room.IsSolid(3.8f, 7.5f));
    }

    TEST_CASE("It follows the map's place, turn and scale") {
        Room room;
        room.Map->SetTile(1, 3, 2, Wall);

        auto& transform = room.Ground.GetComponent<TransformComponent>();
        transform.Scale = { 2.0f, -1.0f, 1.0f };
        CHECK(room.IsSolid(7.5f, 12.5f));
        CHECK_FALSE(room.IsSolid(3.5f, 7.5f));

        transform.Scale = { 1.0f, 1.0f, 1.0f };
        transform.Rotation = { 0.0f, 0.0f, DEG_TO_RAD(90.0f) };
        CHECK(room.IsSolid(2.5f, 13.5f));
        CHECK_FALSE(room.IsSolid(3.5f, 7.5f));

        transform.Scale = { 0.0f, 1.0f, 1.0f };
        CHECK_FALSE(room.IsSolid(2.5f, 13.5f));
    }

    TEST_CASE("It needs the component, and can be switched off") {
        Room room;
        room.Map->SetTile(1, 3, 2, Wall);

        room.Ground.GetComponent<TileMapColliderComponent>().Enabled = false;
        CHECK_FALSE(room.IsSolid(3.5f, 7.5f));

        room.Ground.RemoveComponent<TileMapColliderComponent>();
        CHECK_FALSE(room.IsSolid(3.5f, 7.5f));
    }

    TEST_CASE("Colliders without a map or a sprite do nothing") {
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->CreateEntity("NoMap").AddComponent<TileMapColliderComponent>();
        scene->CreateEntity("NoSprite").AddComponent<SpriteColliderComponent>();

        CHECK(scene->GetPhysics().GetShapesNear({ { -100.0f, -100.0f }, { 100.0f, 100.0f } }).empty());
    }

    TEST_CASE("A ray stops at the first wall tile") {
        Room room;
        room.Map->Fill(1, 6, 0, 1, 10, Wall);

        auto hit = room.Area->GetPhysics().Raycast({ 0.5f, 4.5f }, { 9.5f, 4.5f }, { CollisionTags::Solid });
        REQUIRE(hit);
        CHECK(hit->Owner == room.Ground);
        CHECK(hit->Distance == doctest::Approx(5.5f));
    }

    TEST_CASE("A long ray finds the same wall as many short ones") {
        Random::Seed(21);
        Room room;
        room.Map->GetTileSet()->AddCollider(Wall, { CollisionShape2D::Box({ 16.0f, 4.0f }, { 60.0f, 8.0f }), CollisionTags::Solid });
        for (int i = 0; i < 12; i++)
            room.Map->SetTile(1, Random::Int(0, 9), Random::Int(0, 9), Wall);

        PhysicsWorld2D& physics = room.Area->GetPhysics();
        for (int i = 0; i < 300; i++) {
            Vec2f from(Random::Float(-3.0f, 13.0f), Random::Float(-3.0f, 13.0f)), to(Random::Float(-3.0f, 13.0f), Random::Float(-3.0f, 13.0f));
            auto hit = physics.Raycast(from, to, { CollisionTags::Solid });

            std::optional<float> expected;
            for (int part = 0; part < 10 && !expected; part++) {
                Vec2f step = (to - from) * 0.1f;
                Vec2f start = from + step * (float)part;
                if (auto found = physics.Raycast(start, start + step, { CollisionTags::Solid }))
                    expected = found->Distance + Vec2f::Magnitude(start - from);
            }

            REQUIRE(hit.has_value() == expected.has_value());
            if (hit)
                CHECK(hit->Distance == doctest::Approx(*expected).epsilon(0.001));
        }
    }

    TEST_CASE("A long ray isn't fooled by a far hit on something that starts close by") {
        Room room;
        room.Map->GetTileSet()->AddCollider(Plank, { CollisionShape2D::Capsule({ 8.0f, 5.0f }, { 88.0f, 122.0f }, 1.0f), CollisionTags::Solid });
        room.Map->SetTile(1, 2, 9, Plank);
        CHECK(room.Area->GetPhysics().Raycast({ 0.0f, 0.0f }, { 8.0f, 8.0f }, { CollisionTags::Solid })->Distance > 9.0f);

        room.Map->SetTile(1, 5, 4, Wall);
        CHECK(room.Area->GetPhysics().Raycast({ 0.0f, 0.0f }, { 8.0f, 8.0f }, { CollisionTags::Solid })->Distance == doctest::Approx(7.071f));
    }

    TEST_CASE("Shapes that stick out of their tile count too") {
        Room room;
        room.Map->GetTileSet()->AddCollider(Wall, { CollisionShape2D::Box({ 16.0f, 0.0f }, { 40.0f, 16.0f }), CollisionTags::Solid });
        room.Map->SetTile(1, 3, 2, Wall);

        CHECK(room.IsSolid(6.2f, 7.5f));
        CHECK_FALSE(room.IsSolid(6.7f, 7.5f));
    }

    TEST_CASE("A fast mover meets the nearest tile") {
        Room room;
        room.Map->Fill(1, 3, 5, 3, 1, Plate);

        Entity arrow = room.Area->CreateEntity("Arrow");
        arrow.GetComponent<TransformComponent>().Translation = { 9.0f, 4.5f, 0.0f };
        arrow.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.2f), CollisionTags::Body });
        arrow.AddComponent<MoverComponent2D>().Velocity = { -8.0f / Step, 0.0f };

        room.Area->OnPlay();
        room.Area->OnFixedUpdateRuntime(Step);

        std::vector<Contact2D> touching = room.Area->GetPhysics().GetTouching(arrow);
        REQUIRE(touching.size() == 1);
        CHECK(touching[0].Point.X == doctest::Approx(6.0f));
    }

    TEST_CASE("A map is one thing per tag") {
        Room room;
        room.Map->Fill(1, 0, 5, 10, 1, Wall);
        room.Map->Fill(1, 0, 4, 10, 1, Plate);

        Entity hero = room.Area->CreateEntity("Hero");
        hero.GetComponent<TransformComponent>().Translation = { 1.0f, 5.5f, 0.0f };
        hero.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.495f), CollisionTags::Body, "Feet" });
        hero.AddComponent<MoverComponent2D>().Velocity = { 30.0f, 0.0f };

        room.Area->OnPlay();
        for (int i = 0; i < 14; i++) {
            room.Area->OnFixedUpdateRuntime(Step);
            CHECK(room.Area->GetPhysics().GetTouching(hero).size() == 2);
        }
        CHECK(hero.GetComponent<TransformComponent>().Translation.X == doctest::Approx(8.0f));
    }
}
