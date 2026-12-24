#include <doctest/doctest.h>
#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Core/ThaneCommon.h>
#include <Prompts/PromptSet.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Cells );

    const std::string s_TwoWideThreeHigh = "P6 4 6 255\n" + std::string(4 * 6 * 3, '\x7f');

    struct Project {
        TempFolder Folder;
        Ref<TextureAsset> Texture = CreateRef<TextureAsset>();

        Project() {
            AssetTypes::RegisterEngineTypes();

            REQUIRE(SaveFile(Folder / "keys.ppm", s_TwoWideThreeHigh));
            REQUIRE(Texture->Import(Folder / "keys.ppm"));

            Reopen();
            REQUIRE(AssetManager::Save(Texture, "Keys.thebble"));
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Reopen() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };
}

TEST_SUITE("PromptSet") {
    TEST_CASE("Cells are counted from the top left") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCell(KeyCode::E, { 0, 0 });
        set->SetCell(MouseCode::ButtonLeft, { 1, 2 });

        CHECK(set->GetRegion(KeyCode::E) == Recti { 0, 4, 2, 2 });
        CHECK(set->GetRegion(MouseCode::ButtonLeft) == Recti { 2, 0, 2, 2 });
        CHECK_FALSE(set->GetRegion(KeyCode::Q));

        set->SetCell(KeyCode::E, { 1, 1 });
        CHECK(set->GetRegion(KeyCode::E) == Recti { 2, 2, 2, 2 });
    }

    TEST_CASE("A wide key covers more than one column") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCell(KeyCode::Space, { 0, 1, 2 });
        CHECK(set->GetRegion(KeyCode::Space) == Recti { 0, 2, 4, 2 });

        set->SetCell(KeyCode::Space, { 1, 1, 2 });
        CHECK_FALSE(set->GetRegion(KeyCode::Space));

        set->SetCell(KeyCode::Space, { 0, 1, 0 });
        CHECK_FALSE(set->GetRegion(KeyCode::Space));
    }

    TEST_CASE("Cells without a size have no pictures") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 0);
        set->SetCell(KeyCode::E, { 0, 0 });
        CHECK_FALSE(set->GetRegion(KeyCode::E));
    }

    TEST_CASE("A cell outside the sheet has no picture, and says so once") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCodeName("Keys");

        SUBCASE("Too far right") { set->SetCell(KeyCode::E, { 2, 0 }); }
        SUBCASE("Too far down") { set->SetCell(KeyCode::E, { 0, 3 }); }
        SUBCASE("Below zero") { set->SetCell(KeyCode::E, { -1, 0 }); }

        ErrorLog log;
        CHECK(set->GetPicture(KeyCode::E) == nullptr);
        CHECK(set->GetPicture(KeyCode::E) == nullptr);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Key.E") != std::string::npos);

        set->SetCell(KeyCode::E, { 5, 5 });
        CHECK(set->GetPicture(KeyCode::E) == nullptr);
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("A set without a picture to cut from says so once") {
        Ref<PromptSet> set = PromptSet::Create(nullptr, 2);
        set->SetCell(KeyCode::E, { 0, 0 });
        set->SetCell(KeyCode::Q, { 1, 0 });

        ErrorLog log;
        CHECK(set->GetPicture(KeyCode::E) == nullptr);
        CHECK(set->GetPicture(KeyCode::Q) == nullptr);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A bad cell is named and skipped, and the others are kept") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCell(KeyCode::E, { 0, 0 });
        set->SetCell(KeyCode::Q, { 1, 0 });

        YAML::Node data;
        set->Serialize(data);

        std::string badCell;
        SUBCASE("A word") { badCell = "left"; }
        SUBCASE("Only a column") { badCell = "[1]"; }
        SUBCASE("No columns wide") { badCell = "[0, 0, 0]"; }
        SUBCASE("A word for the columns") { badCell = "[0, 0, a]"; }
        SUBCASE("Too many numbers") { badCell = "[0, 0, 1, 1]"; }
        data[Str::Cells][InputCode(KeyCode::Q).GetName()] = YAML::Load(badCell);

        ErrorLog log;
        PromptSet loaded;
        CHECK(loaded.Deserialize(data, 1));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Key.Q") != std::string::npos);
        CHECK(loaded.GetCells().size() == 1);
    }

    TEST_CASE("Everything in a set is saved") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCodeName("Keys");
        set->SetCell(KeyCode::E, { 1, 2 });
        set->SetCell(GamepadCode::South, { 0, 1 });
        set->SetCell(KeyCode::Space, { 0, 0, 2 });
        REQUIRE(AssetManager::Save(set, "KeyPrompts.thebble"));

        project.Reopen();
        Ref<PromptSet> loaded = AssetManager::Load<PromptSet>("Keys");
        CHECK(loaded->GetCells() == set->GetCells());
        CHECK(loaded->GetRegion(KeyCode::E) == Recti { 2, 0, 2, 2 });
    }

    TEST_CASE("An input that isn't known is named, and kept when saving") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 2);
        set->SetCell(InputCode::FromName("Key.Spcae"), { 0, 0 });
        REQUIRE(AssetFile::Save(*set, project.Folder / "Keys.thebble"));

        ErrorLog log;
        Ref<PromptSet> loaded = AssetFile::Load<PromptSet>(project.Folder / "Keys.thebble");
        REQUIRE(loaded);
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Key.Space") != std::string::npos);
        CHECK(loaded->GetCells() == set->GetCells());
    }

    TEST_CASE("A set without a cell size isn't loaded") {
        Project project;
        Ref<PromptSet> set = PromptSet::Create(project.Texture, 0);
        REQUIRE(AssetFile::Save(*set, project.Folder / "Keys.thebble"));
        CHECK_FALSE(AssetFile::Load<PromptSet>(project.Folder / "Keys.thebble"));
    }
}
