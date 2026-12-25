#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Camp  );
    Str( Water );

    constexpr char s_File[]            = "Camp.thane";
    constexpr char s_Assets[]          = "content";
    constexpr char s_Raw[]             = "my art";
    constexpr char s_Save[]            = "Slot 1";

    const std::string s_InputStart     = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\nInput:\n";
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
        camp.Name = Str::Camp;
        camp.AssetFolder = s_Assets;
        camp.RawFolder = s_Raw;
        camp.WindowSize = { 640, 360 };
        camp.Icon = Thane::GUID::Generate();
        camp.StartScene = Thane::GUID::Generate();
        camp.StartSave = s_Save;
        camp.PlayerFolder = Str::Camp;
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
        CHECK(loaded.StartSave == camp.StartSave);
        CHECK(loaded.PlayerFolder == camp.PlayerFolder);
        CHECK(loaded.ActionSets == camp.ActionSets);
    }

    TEST_CASE("The window, icon, start scene and saves can be left out") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n"));

        ProjectSettings loaded = ProjectSettings::Load(folder / s_File);
        CHECK(loaded.Name == Str::Camp);
        CHECK(loaded.WindowSize.X == ProjectSettings().WindowSize.X);
        CHECK_FALSE(loaded.Icon.IsValid());
        CHECK_FALSE(loaded.StartScene.IsValid());
        CHECK(loaded.StartSave.empty());
        CHECK(loaded.PlayerFolder.empty());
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

    TEST_CASE("A list where one name belongs is an error with its line") {
        TempFolder folder;
        const std::string camp = "Project: 1\nName: Camp\nAssetFolder: assets\nRawFolder: raw\n";
        REQUIRE_FALSE(LoadedFolder(folder, camp + "StartSave:\nPlayerFolder:\n").empty());

        ErrorLog log;
        CHECK(LoadedFolder(folder, camp + "StartSave: [Slot1]\n").empty());
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors.front().find("line 5") != std::string::npos);

        CHECK(LoadedFolder(folder, camp + "StartSave: Slot1\nPlayerFolder: { Camp: 1 }\n").empty());
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors.back().find("line 6") != std::string::npos);
    }

    TEST_CASE("Collision tags and their answers come back from the file") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Collision.AddTag(Str::Water));
        camp.Collision.SetAnswer(Str::Water, CollisionTags::Body, CollisionAnswer::Block);
        camp.Collision.SetAnswer(Str::Water, Str::Water, CollisionAnswer::Overlap);
        camp.Collision.SetAnswer(CollisionTags::Body, CollisionTags::Body, CollisionAnswer::Ignore);
        REQUIRE(camp.Save(folder / s_File));

        const CollisionTags loaded = ProjectSettings::Load(folder / s_File).Collision;
        REQUIRE(loaded.GetNames() == camp.Collision.GetNames());
        for (uint32_t first = 0; first < loaded.GetNames().size(); first++) {
            for (uint32_t second = 0; second < loaded.GetNames().size(); second++)
                CHECK(loaded.GetAnswer(first, second) == camp.Collision.GetAnswer(first, second));
        }
    }

    TEST_CASE("Everything about the input comes back from the file") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        camp.Input.DeadZones[GamepadCode::LeftStick] = { 0.05f, 0.1f, 0.95f };
        camp.Input.PressPoints[GamepadCode::RightTrigger] = { 0.2f, 0.1f };
        camp.Input.AxisSide = { 0.7f, 0.6f };
        camp.Input.GamepadWithoutFocus = true;
        camp.Input.KeyboardPrompts = Thane::GUID::Generate();
        camp.Input.GamepadPrompts[GamepadKind::Switch] = Thane::GUID::Generate();
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Pad.LeftStick: {RestsUpTo: 0.05, MovesFrom: 0.1, FullFrom: 0.95}") != std::string::npos);
        CHECK(text.find("Pad.RightTrigger: {PressedFrom: 0.2, LetGoBelow: 0.1}") != std::string::npos);
        CHECK(text.find("AxisSide: {PressedFrom: 0.7, LetGoBelow: 0.6}") != std::string::npos);

        InputSettings loaded = ProjectSettings::Load(folder / s_File).Input;
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).RestsUpTo == 0.05f);
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).MovesFrom == 0.1f);
        CHECK(loaded.GetDeadZone(GamepadCode::LeftStick).FullFrom == 0.95f);
        CHECK(loaded.GetPressPoint(GamepadCode::RightTrigger).PressedFrom == 0.2f);
        CHECK(loaded.GetPressPoint(GamepadCode::RightTrigger).LetGoBelow == 0.1f);
        CHECK(loaded.AxisSide.PressedFrom == 0.7f);
        CHECK(loaded.AxisSide.LetGoBelow == 0.6f);
        CHECK(loaded.GamepadWithoutFocus);
        CHECK(loaded.KeyboardPrompts == camp.Input.KeyboardPrompts);
        CHECK(loaded.GamepadPrompts == camp.Input.GamepadPrompts);
    }

    TEST_CASE("A project that sets nothing for its input doesn't write about it") {
        TempFolder folder;

        ProjectSettings camp;
        camp.Folder = folder.Path();
        REQUIRE(camp.Save(folder / s_File));

        std::string text;
        REQUIRE(LoadFile(folder / s_File, text));
        CHECK(text.find("Input") == std::string::npos);
    }

    TEST_CASE("A number that is left out of a dead zone keeps its usual value") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_File, s_InputStart + "  DeadZones:\n    Pad.LeftStick: { MovesFrom: 0.3 }\n"));

        DeadZone zone = ProjectSettings::Load(folder / s_File).Input.GetDeadZone(GamepadCode::LeftStick);
        CHECK(zone.MovesFrom == 0.3f);
        CHECK(zone.RestsUpTo == DeadZone().RestsUpTo);
        CHECK(zone.FullFrom == DeadZone().FullFrom);
    }

    TEST_CASE("Input mistakes in the file are refused, and the error names the word") {
        const std::pair<const char*, const char*> mistakes[] = {
            { "  DeadZone:\n    Pad.LeftStick: {}\n", "DeadZones" },
            { "  DeadZones:\n    Pad.LeftStik: {}\n", "Pad.LeftStick" },
            { "  DeadZones:\n    Pad.LeftStick: { MoveFrom: 0.2 }\n", "MovesFrom" },
            { "  DeadZones:\n    Pad.LeftStick: { MovesFrom: big }\n", "bad conversion" },
            { "  DeadZones:\n    Pad.LeftStick: { MovesFrom: 0.05 }\n", "Pad.LeftStick" },
            { "  PressPoints:\n    Pad.RightTrigger: { PressFrom: 0.2 }\n", "PressedFrom" },
            { "  AxisSide: { PressedFrom: 2 }\n", "AxisSide" },
            { "  GamepadWithoutFocus: sometimes\n", "GamepadWithoutFocus must be true or false" },
            { "  Prompts: { Keybord: ~ }\n", "Keyboard" },
            { "  Prompts: { Xbox: green }\n", "isn't an ID" }
        };

        for (const auto& [text, named] : mistakes) {
            TempFolder folder;
            ErrorLog log;
            CHECK(LoadedFolder(folder, s_InputStart + text).empty());
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(named) != std::string::npos);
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
