#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/Sprite.h>
#include <Core/ThaneCommon.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    Str( Texture );

    constexpr char s_BrokenID[] = "12345";

    const std::string s_Picture   = "P6 1 2 255\n" + std::string("\xff\0\0\0\0\xff", 6);

    struct Project {
        TempFolder Folder;
        Ref<TextureAsset> Texture = CreateRef<TextureAsset>();

        Project() {
            AssetTypes::Register<TextureAsset>();
            AssetTypes::Register<Sprite>();

            REQUIRE(SaveFile(Folder / "tree.ppm", s_Picture));
            REQUIRE(Texture->Import(Folder / "tree.ppm"));

            Reopen();
            REQUIRE(AssetManager::Save(Texture, "Tree.thebble"));
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Reopen() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };

    std::string ReadText(const fs::path& path) {
        std::string text;
        REQUIRE(LoadFile(path, text));
        return text;
    }
}

TEST_SUITE("Sprite") {
    TEST_CASE("The pivot places the sprite, and flips turn around it") {
        Ref<Sprite> sprite = Sprite::Create(nullptr, Recti { 0, 0, 32, 64 });
        sprite->SetPixelsPerUnit(16.0f);
        CHECK(sprite->GetWorldSize() == Vec2f(2.0f, 4.0f));
        CHECK(sprite->GetPivot() == Vec2f(16.0f, 32.0f));
        CHECK(sprite->GetCenterFromPivot() == Vec2f(0.0f, 0.0f));

        sprite->SetPivot({ 8.0f, 0.0f });
        CHECK(sprite->GetCenterFromPivot() == Vec2f(0.5f, 2.0f));
        CHECK(sprite->GetCenterFromPivot(true, false) == Vec2f(-0.5f, 2.0f));
        CHECK(sprite->GetCenterFromPivot(false, true) == Vec2f(0.5f, -2.0f));

        CHECK(sprite->GetPixelFromPivot({ 8.0f, 0.0f }) == Vec2f(0.0f, 0.0f));
        CHECK(sprite->GetPixelFromPivot({ 24.0f, 16.0f }) == Vec2f(1.0f, 1.0f));
        CHECK(sprite->GetPixelFromPivot({ 24.0f, 16.0f }, true, true) == Vec2f(-1.0f, -1.0f));
    }

    TEST_CASE("A sprite takes no shape without points, and no circle without a radius") {
        ErrorLog log;
        Ref<Sprite> sprite = Sprite::Create(nullptr, Recti { 0, 0, 32, 32 });
        sprite->AddCollider({ CollisionShape2D(), "Solid" });
        sprite->SetCodeName("Tree");
        sprite->AddCollider({ CollisionShape2D::Circle({ 1.0f, 1.0f }, 0.0f), "Solid" });

        CHECK(sprite->GetColliders().empty());
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find(sprite->GetID().ToString() + ", Collider") != std::string::npos);
        CHECK(log.Errors[1].find("Tree, Collider") != std::string::npos);
    }

    TEST_CASE("Everything in a sprite is saved") {
        Project project;
        Ref<Sprite> sprite = Sprite::Create(project.Texture, Recti { 1, 2, 30, 40 });
        sprite->SetCodeName("Tree");
        sprite->SetPivot({ 15.5f, 0.0f });
        sprite->SetPixelsPerUnit(16.0f);
        sprite->AddCollider({ CollisionShape2D::Box({ 10.0f, 0.0f }, { 8.0f, 4.0f }), "Solid" });
        sprite->AddCollider({ CollisionShape2D::Circle({ 15.0f, 30.0f }, 9.5f), "Leaves", "Crown" });
        sprite->AddCollider({ CollisionShape2D::Capsule({ 15.0f, 4.0f }, { 15.0f, 20.0f }, 3.0f), "Solid", "", false });
        REQUIRE(AssetManager::Save(sprite, "sprites/Tree.thebble"));

        sprite = nullptr;
        project.Reopen();
        Ref<Sprite> loaded = AssetManager::Load<Sprite>("Tree");
        CHECK(loaded->GetRegion() == Recti { 1, 2, 30, 40 });
        CHECK(loaded->GetPivot() == Vec2f(15.5f, 0.0f));
        CHECK(loaded->GetPixelsPerUnit() == 16.0f);

        REQUIRE(loaded->GetColliders().size() == 3);
        const CollisionShape2D& box = loaded->GetColliders()[0].Shape;
        CHECK(box.Type == CollisionShape2D::ShapeType::Polygon);
        CHECK(box.Points == std::vector<Vec2f> { { 10.0f, 0.0f }, { 18.0f, 0.0f }, { 18.0f, 4.0f }, { 10.0f, 4.0f } });

        const CollisionShape2D& circle = loaded->GetColliders()[1].Shape;
        CHECK(circle.Type == CollisionShape2D::ShapeType::Circle);
        CHECK(circle.Radius == 9.5f);
        CHECK(loaded->GetColliders()[2].Shape.Points.size() == 2);

        CHECK(loaded->GetColliders()[0].Tag == "Solid");
        CHECK(loaded->GetColliders()[0].Name == "Collider");
        CHECK(loaded->GetColliders()[1].Name == "Crown");
        CHECK(loaded->GetColliders()[2].Name == "Collider1");
        CHECK_FALSE(loaded->GetColliders()[2].Enabled);
    }

    TEST_CASE("A link to a missing texture survives saving") {
        Project project;
        std::string textureID = project.Texture->GetID().ToString();
        Ref<Sprite> sprite = Sprite::Create(project.Texture, Recti { 0, 0, 1, 1 });
        sprite->SetCodeName("Tree");
        REQUIRE(AssetManager::Save(sprite, "Sprite.thebble"));

        fs::remove(project.Folder / "assets/Tree.thebble");
        project.Reopen();
        sprite = AssetManager::Load<Sprite>("Tree");
        CHECK(sprite->GetWorldSize() == Vec2f(1.0f, 1.0f) * (1.0f / Sprite::DefaultPixelsPerUnit));

        REQUIRE(AssetManager::Save(sprite, "Sprite.thebble"));
        CHECK(ReadText(project.Folder / "assets/Sprite.thebble").find(textureID) != std::string::npos);
    }

    TEST_CASE("A sprite without a usable link still loads") {
        Sprite sprite;
        YAML::Node data;

        SUBCASE("No texture") {
            sprite.Serialize(data);
            CHECK(data[Str::Texture].IsNull());
        }
        SUBCASE("Broken ID") {
            sprite.Serialize(data);
            data[Str::Texture] = s_BrokenID;
        }

        Sprite loaded;
        REQUIRE(loaded.Deserialize(data, 1));

        YAML::Node savedAgain;
        loaded.Serialize(savedAgain);
        CHECK(savedAgain[Str::Texture].IsNull());
    }

    TEST_CASE("Broken sprites aren't loaded") {
        Project project;
        Ref<Sprite> sprite = Sprite::Create(project.Texture, Recti { 0, 0, 32, 32 });
        sprite->SetCodeName("Tree");
        sprite->AddCollider({ CollisionShape2D::Circle({ 1.0f, 1.0f }, 5.0f), "Solid" });
        REQUIRE(AssetManager::Save(sprite, "Sprite.thebble"));
        std::string good = ReadText(project.Folder / "assets/Sprite.thebble");

        auto isRefused = [&](const std::string& from, const std::string& to) {
            std::string broken = good;
            REQUIRE(broken.find(from) != std::string::npos);
            broken.replace(broken.find(from), from.size(), to);
            REQUIRE(SaveFile(project.Folder / "assets/Sprite.thebble", broken));
            return !AssetFile::Load(project.Folder / "assets/Sprite.thebble");
        };

        CHECK_FALSE(isRefused("Solid", "Solid"));
        CHECK(isRefused("PixelsPerUnit: 32", "PixelsPerUnit: 0"));
        CHECK(isRefused("[0, 0, 32, 32]", "[0, 0, 32]"));
        CHECK(isRefused("[0, 0, 32, 32]", "[0, 0, -32, 32]"));
        CHECK(isRefused("Radius: 5", "Radius: 0"));
        CHECK(isRefused("Type: Circle", "Type: Capsule"));
        CHECK(isRefused("Type: Circle", "Type: Star"));
    }
}
