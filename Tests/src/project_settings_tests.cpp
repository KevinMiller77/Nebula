#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    StrKey( Camp  );
    StrKey( Water );

    constexpr char s_File[]            = "Camp.thane";
    constexpr char s_Assets[]          = "content";
    constexpr char s_Raw[]             = "my art";

    const std::string s_CollisionStart = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nCollision:\n";

    std::filesystem::path LoadedFolder(const TempFolder& folder, const std::string& text) {
        REQUIRE(SaveFile(folder / s_File, text));
        return ProjectSettings::Load(folder / s_File).Folder;
    }
}

TEST_SUITE("ProjectSettings") {
    TEST_CASE("A project comes back from its file as it was") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Name = StrKey::Camp;
        camp.AssetFolder = s_Assets;
        camp.RawFolder = s_Raw;
        camp.WindowSize = { 640, 360 };
        camp.Icon = Thane::GUID::Generate();
        camp.StartScene = Thane::GUID::Generate();
        camp.ActionSets = { Thane::GUID::Generate(), Thane::GUID::Generate() };
        REQUIRE(camp.Save(folder / s_File));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File);
        CHECK(loaded.Name == camp.Name);
        CHECK(loaded.Folder == folder.Path());
        CHECK(loaded.AssetFolder == camp.AssetFolder);
        CHECK(loaded.RawFolder == camp.RawFolder);
        CHECK(loaded.WindowSize.X == 640);
        CHECK(loaded.WindowSize.Y == 360);
        CHECK(loaded.Icon == camp.Icon);
        CHECK(loaded.StartScene == camp.StartScene);
        CHECK(loaded.ActionSets == camp.ActionSets);
    }

    TEST_CASE("The window, icon and start scene can be left out") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n"));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File);
        CHECK(loaded.Name == StrKey::Camp);
        CHECK(loaded.WindowSize.X == ProjectSettings().WindowSize.X);
        CHECK_FALSE(loaded.Icon.IsValid());
        CHECK_FALSE(loaded.StartScene.IsValid());
    }

    TEST_CASE("A broken project file gives a project without a folder") {
        TempFolder folder;
        CHECK(ProjectSettings::Load(folder / s_File).Folder.empty());

        CHECK(LoadedFolder(folder, "").empty());
        CHECK(LoadedFolder(folder, "just words").empty());
        CHECK(LoadedFolder(folder, "Name: Camp\n").empty());
        CHECK(LoadedFolder(folder, "Project: 1\nName: [unfinished\n").empty());
        CHECK(LoadedFolder(folder, "Project: 99\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n").empty());
        CHECK(LoadedFolder(folder, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nIcon: tree\n").empty());
    }

    TEST_CASE("Collision tags and their answers come back from the file") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Collision.AddTag(StrKey::Water));
        camp.Collision.SetAnswer(StrKey::Water, CollisionTags::Body, CollisionAnswer::Block);
        camp.Collision.SetAnswer(StrKey::Water, StrKey::Water, CollisionAnswer::Overlap);
        camp.Collision.SetAnswer(CollisionTags::Body, CollisionTags::Body, CollisionAnswer::Ignore);
        REQUIRE(camp.Save(folder / s_File));

        const CollisionTags loaded = ProjectSettings::Load(folder / s_File).Collision;
        REQUIRE(loaded.GetNames() == camp.Collision.GetNames());
        for (uint32_t first = 0; first < loaded.GetNames().size(); first++) {
            for (uint32_t second = 0; second < loaded.GetNames().size(); second++)
                CHECK(loaded.GetAnswer(first, second) == camp.Collision.GetAnswer(first, second));
        }
    }

    TEST_CASE("Collision mistakes in the file are refused") {
        TempFolder folder;
        CHECK_FALSE(LoadedFolder(folder, s_CollisionStart + "  Tags: [Water, Water]\n  Block:\n    - [Water, Body]\n    - [Body, Water]\n").empty());

        CHECK(LoadedFolder(folder, s_CollisionStart + "  Block:\n    - [Water, Body]\n").empty());
        CHECK(LoadedFolder(folder, s_CollisionStart + "  Block:\n    - [Body]\n").empty());
        CHECK(LoadedFolder(folder, s_CollisionStart + "  Block:\n    - [Solid, Trigger]\n  Overlap:\n    - [Trigger, Solid]\n").empty());
    }
}
