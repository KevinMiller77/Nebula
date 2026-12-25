#include <doctest/doctest.h>

#include <Actions/ActionSet.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/TextureAsset.h>
#include <Commands.h>
#include <Core/EngineAssets.h>
#include <Core/ProjectSettings.h>
#include <NewGame.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    struct Camp {
        Camp() {
            AssetTypes::RegisterEngineTypes();

            ProjectSettings settings;
            settings.Name = "Camp";
            settings.RawFolder = "raw";
            REQUIRE(settings.Save(Folder / "Camp.thane"));

            UseIcon("icons/thane_32x32.png");
            fs::current_path(Folder.Path());
        }

        ~Camp() {
            fs::current_path(m_Before);
            AssetManager::Open(Folder / "missing", "raw");
        }

        void UseIcon(const std::string& icon) {
            fs::create_directories(Folder / "raw/art");
            fs::copy_file(EngineAssets::Path(icon), Folder / "raw/art/Tree.png", fs::copy_options::overwrite_existing);
        }

        size_t FileSize(const std::string& codeName) const { return AssetManager::Load<TextureAsset>(codeName)->GetFile().size(); }

        TempFolder Folder;

    private:
        fs::path m_Before = fs::current_path();
    };
}

TEST_SUITE("Commands") {
    TEST_CASE("A picture is imported, reimported and copied") {
        Camp camp;
        REQUIRE(Commands::Import("raw/art/Tree.png", ""));
        CHECK(fs::exists(camp.Folder / "assets/art/Tree.thebble"));
        Thane::GUID id = AssetManager::GetAll()[0].Header.ID;
        size_t small = camp.FileSize("Tree");

        camp.UseIcon("icons/thane_64x64.png");
        REQUIRE(Commands::Reimport("art/Tree", ""));
        CHECK(AssetManager::GetAll()[0].Header.ID == id);
        CHECK(camp.FileSize("Tree") > small);

        REQUIRE(Commands::Copy("assets/art/Tree.thebble", "Bush"));
        CHECK(camp.FileSize("Bush") == camp.FileSize("Tree"));
        CHECK(Commands::Check(""));
    }

    TEST_CASE("Paths can start from the folder you are in") {
        Camp camp;
        REQUIRE(Commands::Import("raw/art/Tree.png", "plants/Oak"));
        CHECK(fs::exists(camp.Folder / "assets/plants/Oak.thebble"));

        fs::current_path(camp.Folder / "assets/plants");
        REQUIRE(Commands::Copy("Oak", "Elm"));
        CHECK(fs::exists(camp.Folder / "assets/plants/Elm.thebble"));
    }

    TEST_CASE("An asset from another computer needs its file named to reimport") {
        Camp camp;
        REQUIRE(Commands::Import("raw/art/Tree.png", ""));

        fs::remove_all(camp.Folder / ".thane");
        CHECK_FALSE(Commands::Reimport("art/Tree", ""));
        CHECK(Commands::Reimport("art/Tree", "raw/art/Tree.png"));
        CHECK(Commands::Reimport("art/Tree", ""));
    }

    TEST_CASE("Files Thane can't import are refused") {
        Camp camp;
        REQUIRE(SaveFile(camp.Folder / "raw/notes.doc", "words"));
        REQUIRE(SaveFile(camp.Folder / "raw/Wind.metal", "code"));

        CHECK_FALSE(Commands::Import("raw/missing.png", ""));
        CHECK_FALSE(Commands::Import("raw/notes.doc", ""));
        CHECK_FALSE(Commands::Import("raw/Wind.metal", ""));
        CHECK_FALSE(Commands::Import("raw/art/Tree.png", "../Tree"));
        CHECK_FALSE(Commands::Copy("Nothing", "Something"));
    }

    TEST_CASE("Commands need a project") {
        Camp camp;
        fs::remove(camp.Folder / "Camp.thane");

        CHECK_FALSE(Commands::Import("raw/art/Tree.png", ""));
        CHECK_FALSE(Commands::Check(""));
        CHECK_FALSE(fs::exists(camp.Folder / "assets"));
    }

    TEST_CASE("A new game has a project without problems") {
        TempFolder folder;
        REQUIRE(NewGame::WriteFiles(folder.Path(), "Lost Lake"));

        ProjectSettings project = ProjectSettings::Load(folder / "LostLake.thane");
        CHECK(project.Name == "Lost Lake");
        CHECK(project.PlayerFolder == "LostLake");

        Ref<ActionSet> world = AssetFile::Load<ActionSet>(folder / "assets/input/World.thebble");
        REQUIRE(world);
        CHECK(project.ActionSets == std::vector { world->GetID() });
        CHECK(world->GetActions().size() == 3);

        CHECK(Commands::Check(folder.Path()));
        CHECK(fs::exists(folder / "src/main.cpp"));
        CHECK(fs::exists(folder / ".gitignore"));

        std::string premake;
        REQUIRE(LoadFile(folder / "premake5.lua", premake));
        CHECK(premake.find("project \"LostLake\"") != std::string::npos);
        CHECK(premake.find('@') == std::string::npos);
    }

    TEST_CASE("Names that can't be a game's folder are refused") {
        CHECK(NewGame::TargetName("Lost Lake 2") == "LostLake2");
        CHECK(NewGame::TargetName("../..").empty());
        CHECK(NewGame::TargetName("").empty());
        CHECK(NewGame::TargetName("thane").empty());
    }
}
