#include <doctest/doctest.h>

#include <Thane.h>

using namespace Thane;

namespace {
    constexpr float Step = 1.0f / 60.0f;

    constexpr int32_t Floor = 0;
    constexpr int32_t Wall  = 1;
    constexpr int32_t Slope = 2;
    constexpr int32_t Plate = 3;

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

    TEST_CASE("A ray stops at the first wall tile") {
        Room room;
        room.Map->Fill(1, 6, 0, 1, 10, Wall);

        auto hit = room.Area->GetPhysics().Raycast({ 0.5f, 4.5f }, { 9.5f, 4.5f }, { CollisionTags::Solid });
        REQUIRE(hit);
        CHECK(hit->Owner == room.Ground);
        CHECK(hit->Distance == doctest::Approx(5.5f));
    }

    TEST_CASE("Shapes that stick out of their tile count too") {
        Room room;
        room.Map->GetTileSet()->AddCollider(Wall, { CollisionShape2D::Box({ 16.0f, 0.0f }, { 40.0f, 16.0f }), CollisionTags::Solid });
        room.Map->SetTile(1, 3, 2, Wall);

        CHECK(room.IsSolid(6.2f, 7.5f));
        CHECK_FALSE(room.IsSolid(6.7f, 7.5f));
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
