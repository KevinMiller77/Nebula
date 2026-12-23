#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    constexpr char s_File[]   = "Camp.thane";
    constexpr char s_Camp[]   = "Camp";
    constexpr char s_Assets[] = "content";
    constexpr char s_Raw[]    = "my art";

    std::filesystem::path LoadedFolder(const TempFolder& folder, const std::string& text) {
        REQUIRE(SaveFile(folder / s_File, text));
        return ProjectSettings::Load(folder / s_File).Folder;
    }
}

TEST_SUITE("ProjectSettings") {
    TEST_CASE("A project comes back from its file as it was") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Name = s_Camp;
        camp.AssetFolder = s_Assets;
        camp.RawFolder = s_Raw;
        camp.WindowSize = { 640, 360 };
        camp.Icon = Thane::GUID::Generate();
        camp.StartScene = Thane::GUID::Generate();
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
    }

    TEST_CASE("The window, icon and start scene can be left out") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n"));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File);
        CHECK(loaded.Name == s_Camp);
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
}
