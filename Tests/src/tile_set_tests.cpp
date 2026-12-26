#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/TileSet.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    struct SavedTileSet {
        TempFolder Folder;
        Ref<TileSet> Tiles = CreateRef<TileSet>(CreateRef<TextureAsset>(), 32, 16);

        SavedTileSet() {
            AssetTypes::Register<TextureAsset>();
            AssetTypes::Register<TileSet>();
            Tiles->SetCodeName("Ground");
        }

        fs::path File() const { return Folder / "Ground.thebble"; }

        Ref<TileSet> SaveAndLoad() const {
            REQUIRE(AssetFile::Save(*Tiles, File()));
            return std::dynamic_pointer_cast<TileSet>(AssetFile::Load(File()));
        }
    };

    std::string ReadText(const fs::path& path) {
        std::string text;
        REQUIRE(LoadFile(path, text));
        return text;
    }
}

TEST_SUITE("TileSet") {
    TEST_CASE("Each tile has its own shapes and tags") {
        TileSet tiles(CreateRef<TextureAsset>(), 32, 32);
        tiles.AddTag(3, "Water");
        tiles.AddTag(3, "Water");
        tiles.AddCollider(3, { CollisionShape2D::Box({ 0.0f, 0.0f }, { 32.0f, 16.0f }), "Solid" });

        CHECK(tiles.HasTag(3, "Water"));
        CHECK_FALSE(tiles.HasTag(3, "Grass"));
        CHECK_FALSE(tiles.HasTag(2, "Water"));
        CHECK(tiles.GetColliders(3).size() == 1);
        CHECK(tiles.GetColliders(2).empty());

        tiles.RemoveTag(3, "Water");
        tiles.ClearColliders(3);
        CHECK_FALSE(tiles.HasTag(3, "Water"));
        CHECK(tiles.GetColliders(3).empty());
    }

    TEST_CASE("A tile takes no shape without points") {
        ErrorLog log;
        TileSet tiles(CreateRef<TextureAsset>(), 32, 32);
        tiles.SetCodeName("Forest");
        tiles.AddCollider(3, { CollisionShape2D(), "Solid" });

        CHECK(tiles.GetTilesWithColliders().empty());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Forest, tile 3, Collider") != std::string::npos);
    }

    TEST_CASE("Everything in a tile set is saved") {
        SavedTileSet saved;
        saved.Tiles->SetMargin(2);
        saved.Tiles->SetSpacing(1);
        saved.Tiles->AddTag(0, "Grass");
        saved.Tiles->AddTag(12, "Water");
        saved.Tiles->AddTag(12, "Deep");
        saved.Tiles->AddCollider(12, { CollisionShape2D::Box({ 0.0f, 0.0f }, { 32.0f, 16.0f }), "Solid" });
        saved.Tiles->AddCollider(12, { CollisionShape2D::Circle({ 16.0f, 8.0f }, 4.0f), "Whirlpool" });

        Ref<TileSet> loaded = saved.SaveAndLoad();
        REQUIRE(loaded);
        CHECK(loaded->GetTileWidth() == 32);
        CHECK(loaded->GetTileHeight() == 16);
        CHECK(loaded->GetMargin() == 2);
        CHECK(loaded->GetSpacing() == 1);

        CHECK(loaded->HasTag(0, "Grass"));
        CHECK(loaded->HasTag(12, "Water"));
        CHECK(loaded->HasTag(12, "Deep"));
        CHECK(loaded->GetColliders(0).empty());
        REQUIRE(loaded->GetColliders(12).size() == 2);
        CHECK(loaded->GetColliders(12)[0].Shape.Points.size() == 4);
        CHECK(loaded->GetColliders(12)[1].Tag == "Whirlpool");
    }

    TEST_CASE("A tile set without tile details can be saved") {
        SavedTileSet saved;
        CHECK(saved.SaveAndLoad());
        CHECK(ReadText(saved.File()).find("Tiles:") == std::string::npos);
    }

    TEST_CASE("Broken tile sets aren't loaded") {
        SavedTileSet saved;
        saved.Tiles->AddTag(7, "Water");
        saved.Tiles->AddCollider(7, { CollisionShape2D::Circle({ 16.0f, 8.0f }, 4.0f), "Solid" });
        REQUIRE(saved.SaveAndLoad());
        std::string good = ReadText(saved.File());

        auto isRefused = [&](const std::string& from, const std::string& to) {
            std::string broken = good;
            REQUIRE(broken.find(from) != std::string::npos);
            broken.replace(broken.find(from), from.size(), to);
            REQUIRE(SaveFile(saved.File(), broken));
            return !AssetFile::Load(saved.File());
        };

        CHECK_FALSE(isRefused("Water", "Water"));
        CHECK(isRefused("TileSize: [32, 16]", "TileSize: [32, 0]"));
        CHECK(isRefused("TileSize: [32, 16]", "TileSize: 32"));
        CHECK(isRefused("Margin: 0", "Margin: -1"));
        CHECK(isRefused("Spacing: 0", "Spacing: -1"));
        CHECK(isRefused("Tile: 7", "Tile: -7"));
        CHECK(isRefused("Radius: 4", "Radius: 0"));
    }
}
