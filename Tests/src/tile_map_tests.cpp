#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/TileMap.h>
#include <Core/ThaneCommon.h>

using namespace Thane;

namespace {
    Str( Layers );
    Str( Name   );
    Str( Ground );

    YAML::Node Saved(const TileMap& map) {
        YAML::Node data;
        map.Serialize(data);

        return YAML::Load(YAML::Dump(data));
    }
}

TEST_SUITE("TileMap") {
    TEST_CASE("Tiles outside the map are ignored") {
        TileMap map(CreateRef<TileSet>(), 3, 2);
        map.AddLayer("Ground", 1);
        map.Fill(0, 2, 0, 5, 5, 7);
        map.SetTile(1, 0, 0, 7);

        CHECK(map.GetTile(0, 1, 0) == 1);
        CHECK(map.GetTile(0, 2, 1) == 7);
        CHECK(map.GetTile(0, 3, 0) == TileMap::Empty);
        CHECK(map.GetTile(1, 0, 0) == TileMap::Empty);
    }

    TEST_CASE("Every layer has a name of its own, also in a file someone edited") {
        TileMap map(CreateRef<TileSet>(), 1, 1);
        map.AddLayer(Str::Ground);
        map.AddLayer(Str::Ground);
        map.AddLayer("");
        CHECK(map.GetLayers()[1].Name == "Ground1");
        CHECK(map.GetLayers()[2].Name == "Layer");

        YAML::Node data = Saved(map);
        data[Str::Layers][1][Str::Name] = Str::Ground;
        data[Str::Layers][2].remove(Str::Name);

        TileMap loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetLayers()[1].Name == "Ground1");
        CHECK(loaded.GetLayers()[2].Name == "Layer");
    }

    TEST_CASE("Tile pixels are placed from the map's top-left corner") {
        TileMap map(CreateRef<TileSet>(Ref<TextureAsset>(), 32, 16), 3, 2, 2.0f);

        CHECK(map.GetPixelFromCorner(0, 0, { 0.0f, 16.0f }) == Vec2f(0.0f, 0.0f));
        CHECK(map.GetPixelFromCorner(0, 0, { 0.0f, 0.0f }) == Vec2f(0.0f, -2.0f));
        CHECK(map.GetPixelFromCorner(2, 1, { 16.0f, 8.0f }) == Vec2f(5.0f, -3.0f));
    }

    TEST_CASE("Saving keeps everything") {
        Ref<TileSet> tiles = CreateRef<TileSet>();
        TileMap map(tiles, 3, 2, 0.5f);
        map.AddLayer("Ground", 4);
        map.AddLayer("Decor");
        map.SetTile(1, 2, 1, 12);
        map.SetLayerTint(1, { 1.0f, 0.5f, 0.25f, 1.0f });
        map.SetLayerVisible(1, false);
        map.SetLayerSortLayer(1, -3);

        YAML::Node data = Saved(map);
        CHECK(data["TileSet"].as<std::string>() == tiles->GetID().ToString());
        CHECK(data["Layers"][1]["Rows"][1].as<std::string>() == "-1 -1 12");

        TileMap loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetWidth() == 3);
        CHECK(loaded.GetHeight() == 2);
        CHECK(loaded.GetTileSize() == 0.5f);
        CHECK(loaded.GetTile(1, 2, 1) == 12);
        CHECK(YAML::Dump(Saved(loaded)["Layers"]) == YAML::Dump(data["Layers"]));
    }

    TEST_CASE("Rows that don't fit the size are refused") {
        TileMap map(CreateRef<TileSet>(), 2, 2);
        map.AddLayer("Ground", 0);
        YAML::Node data = Saved(map);
        YAML::Node rows = data["Layers"][0]["Rows"];

        SUBCASE("Short row") { rows[1] = "0"; }
        SUBCASE("Long row") { rows[1] = "0 0 0"; }
        SUBCASE("Not a number") { rows[1] = "0 x"; }
        SUBCASE("Extra row") { rows.push_back("0 0"); }
        SUBCASE("No size") { data["Size"][0] = 0; }

        CHECK_FALSE(TileMap().Deserialize(data, 1));
    }

    TEST_CASE("Its bounds go right and down from the top left corner") {
        TileMap map(nullptr, 4, 3, 2.0f);
        AABB2D bounds = map.GetBounds().GetMoved({ 10.0f, 20.0f });

        CHECK(bounds.Min.X == 10.0f);
        CHECK(bounds.Min.Y == 14.0f);
        CHECK(bounds.Max.X == 18.0f);
        CHECK(bounds.Max.Y == 20.0f);
    }
}
