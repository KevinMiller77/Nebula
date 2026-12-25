#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/TextureAsset.h>
#include <ProjectCheck.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    constexpr char s_TreeID[]    = "11111111-1111-4111-8111-111111111111";
    constexpr char s_ShaderID[]  = "22222222-2222-4222-8222-222222222222";
    constexpr char s_MissingID[] = "33333333-3333-4333-8333-333333333333";
    constexpr char s_SceneID[]   = "44444444-4444-4444-8444-444444444444";

    struct Camp {
        Camp() {
            AssetTypes::RegisterEngineTypes();

            Settings.Name = "Camp";
            Settings.Folder = Folder.Path();
            Settings.RawFolder = "raw";
        }

        void Add(const std::string& name, const std::string& type, const std::string& id, const std::string& data) {
            REQUIRE(SaveFile(Folder / ("assets/" + name), "Thebble: 1\nType: " + type + "\nId: " + id + "\nCodeName: " + name + "\nTypeVersion: 1\nData:\n" + data));
        }

        void AddStartScene() {
            Add("Start.thicket", "Scene", s_SceneID, "  Entities: []\n");
            Settings.StartScene = Thane::GUID::FromString(s_SceneID);
        }

        void AddWind(const std::string& values) {
            Add("Wind.thebble", "Shader", s_ShaderID, "  Source: Wind\n  .metal:\n    CodeHash: a\n    Parameters:\n      Speed: Float\n");
            Add("Sway.thebble", "Material", s_TreeID, std::string("  Shader: ") + s_ShaderID + "\n" + values);
        }

        void AddKeys(const std::string& cellSize, const std::string& cells) {
            TextureAsset sheet;
            REQUIRE(SaveFile(Folder / "keys.ppm", "P6 2 2 255\n" + std::string(2 * 2 * 3, '\x7f')));
            REQUIRE(sheet.Import(Folder / "keys.ppm"));
            REQUIRE(AssetFile::Save(sheet, Folder / "assets/Sheet.thebble"));

            Add("Keys.thebble", "PromptSet", s_TreeID, "  Texture: " + sheet.GetID().ToString() + "\n  CellSize: " + cellSize + "\n  Cells: " + cells + "\n");
        }

        size_t Check() const { return CountProblems(Settings); }

        size_t CountWarnings() const {
            size_t warnings = 0;
            uint32_t sink = Log::AddSink([&](LogLevel level, const char* text) { warnings += level == LogLevel::Warning; }, false);
            Check();
            Log::RemoveSink(sink);

            return warnings;
        }

        TempFolder Folder;
        ProjectSettings Settings;
    };
}

TEST_SUITE("ProjectCheck") {
    TEST_CASE("A new project has no problems, and checking it writes nothing") {
        Camp camp;
        CHECK(camp.Check() == 0);
        CHECK(camp.Folder.FileCount() == 0);
    }

    TEST_CASE("A link to a missing asset is a problem") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_TreeID, std::string("  Texture: ") + s_MissingID + "\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The ID of an entity in a scene isn't a link") {
        Camp camp;
        camp.Add("Town.thicket", "Scene", s_TreeID, std::string("  Entities:\n    - Name: Well\n      Id: ") + s_MissingID + "\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("Copies, repeated names, loose files and broken files are problems") {
        Camp camp;
        camp.Add("Tree.thebble", "Sprite", s_TreeID, "  {}\n");
        CHECK(camp.Check() == 0);

        std::filesystem::copy_file(camp.Folder / "assets/Tree.thebble", camp.Folder / "assets/Tree copy.thebble");
        CHECK(camp.Check() == 1);
        std::filesystem::remove(camp.Folder / "assets/Tree copy.thebble");

        REQUIRE(SaveFile(camp.Folder / "assets/tree.png", "tree"));
        CHECK(camp.Check() == 1);
        std::filesystem::remove(camp.Folder / "assets/tree.png");

        REQUIRE(SaveFile(camp.Folder / "assets/Broken.thebble", "just words"));
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The project's icon and start scene have to exist") {
        Camp camp;
        camp.Settings.Icon = Thane::GUID::FromString(s_TreeID);
        camp.Settings.StartScene = Thane::GUID::FromString(s_MissingID);
        CHECK(camp.Check() == 2);

        camp.Add("Tree.thebble", "Sprite", s_TreeID, "  {}\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A scene has at most one default entry point") {
        const std::string point = "{Name: Door, Components: {EntryPoint: {IsDefault: true}}}";
        const std::string other = "{Name: Gate, Components: {EntryPoint: {IsDefault: false}}}";

        Camp camp;
        camp.Add("Town.thicket", "Scene", s_TreeID, "  Entities: [" + point + ", " + other + ", {Name: Tree}]\n");
        CHECK(camp.Check() == 0);

        camp.Add("Town.thicket", "Scene", s_TreeID, "  Entities: [" + point + ", {Name: Wall, Components: ~, Children: [" + point + "]}]\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("The collision tags of shapes have to be in the project") {
        Camp camp;
        camp.Add("Pond.thebble", "Sprite", s_TreeID, "  Colliders:\n    - {Type: Circle, Tag: Water, Points: [[1, 1]], Radius: 1}\n    - {Type: Circle, Tag: Solid, Points: [[1, 1]], Radius: 1}\n");
        CHECK(camp.Check() == 1);

        camp.Settings.Collision.AddTag("Water");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("A material has to fit its shader") {
        Camp camp;
        camp.AddWind("  Values:\n    Speed: 1.5\n");
        CHECK(camp.Check() == 0);

        camp.AddWind("  Values:\n    Speed: fast\n");
        CHECK(camp.Check() == 1);

        camp.AddWind("  Values:\n    Speed: 1.5\n    Rain: 1\n");
        CHECK(camp.Check() == 1);

        camp.AddWind("  Textures:\n    u_Leaf: ~\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("Action sets have to exist, know their inputs and agree on the kind of an action") {
        Camp camp;
        camp.Settings.ActionSets = { Thane::GUID::FromString(s_TreeID) };
        CHECK(camp.Check() == 1);

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape]}\n");
        CHECK(camp.Check() == 0);

        camp.Add("Boat.thebble", "ActionSet", s_ShaderID, "  Actions:\n    - {Name: Anchor, Inputs: [Key.Spcae]}\n    - {Name: Pause, Kind: Axis}\n");
        CHECK(camp.Check() == 2);
    }

    TEST_CASE("A prompt in a text has to be an action or an input") {
        Camp camp;
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Interact, Inputs: [Key.E, Pad.South]}\n");

        auto countWith = [&](const std::string& text, const std::string& isRich) {
            camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"" + text + "\", RichText: " + isRich + "}\n");
            return camp.Check();
        };

        CHECK(countWith("Press {Interact} or {Pad.South}, {{not this}", "true") == 0);
        CHECK(countWith("Press {Intract} or {Pad.Sout}", "true") == 2);
        CHECK(countWith("Press {Intract}", "false") == 0);

        camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"{Intract}\"}\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("No start scene is a warning, because the game may set it in code") {
        Camp camp;
        CHECK(camp.Check() == 0);
        CHECK(camp.CountWarnings() == 1);

        camp.AddStartScene();
        CHECK(camp.CountWarnings() == 0);
    }

    TEST_CASE("A prompt is only a warning when the game may make its actions in code") {
        Camp camp;
        camp.AddStartScene();
        camp.Add("Town.thicket", "Scene", s_ShaderID, "  Entities:\n    - Components:\n        Text: {Text: \"{Interact}\", RichText: true}\n");
        CHECK(camp.Check() == 0);
        CHECK(camp.CountWarnings() == 1);
    }

    TEST_CASE("A broken scene is one problem, and doesn't end the check") {
        Camp camp;
        camp.AddStartScene();
        for (const char* data : { "  words\n", "  Entities: {a: b}\n", "  Entities:\n    - Children: {x: y}\n", "  Entities:\n    - Components: [Text]\n", "  Entities:\n    - Components: {[Text]: {}}\n",
                                   "  Entities: [words]\n", "  ClearColor: [1, a, 0, 1]\n", "  ClearColor: red\n" }) {
            CAPTURE(data);
            camp.Add("Town.thicket", "Scene", s_ShaderID, data);
            CHECK(camp.Check() == 1);
        }

        camp.Add("Town.thicket", "Scene", s_ShaderID, "  ClearColor:\n  Entities:\n    - Components:\n      Children:\n");
        CHECK(camp.Check() == 0);
    }

    TEST_CASE("The project's prompts have to exist, and name known inputs") {
        Camp camp;
        camp.Settings.Input.KeyboardPrompts = Thane::GUID::FromString(s_TreeID);
        camp.Settings.Input.GamepadPrompts[GamepadKind::Xbox] = Thane::GUID::FromString(s_MissingID);
        CHECK(camp.Check() == 2);

        camp.AddKeys("1", "{Key.E: [0, 0], Key.Spcae: [1, 0]}");
        CHECK(camp.Check() == 2);

        camp.Settings.Input.GamepadPrompts.clear();
        CHECK(camp.Check() == 1);

        camp.Add("Keys.thebble", "Sprite", s_TreeID, "  {}\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("A set of prompts the game can't use is a problem") {
        Camp camp;
        camp.AddKeys("1", "{Key.E: [1, 1], Key.Space: [0, 0, 2]}");
        CHECK(camp.Check() == 0);

        for (const char* cells : { "{Key.E: [0]}", "{Key.E: [2, 0]}", "{Key.E: [1, 0, 2]}", "{Key.E: [0, 0, 0]}", "{Key.E: [a, 0]}", "{Key.E: left}", "[Key.E, Key.Q]", "~" }) {
            CAPTURE(cells);
            camp.AddKeys("1", cells);
            CHECK(camp.Check() == 1);
        }

        camp.AddKeys("0", "{Key.E: [0, 0]}");
        CHECK(camp.Check() == 1);

        camp.Add("Keys.thebble", "PromptSet", s_TreeID, "  CellSize: 1\n  Cells: {Key.E: [0, 0]}\n");
        CHECK(camp.Check() == 1);
    }

    TEST_CASE("An action no gamepad can reach is a warning and not a problem") {
        Camp camp;
        camp.AddStartScene();
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape]}\n");
        CHECK(camp.CountWarnings() == 1);
        CHECK(camp.Check() == 0);

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape, Pad.Start]}\n");
        CHECK(camp.CountWarnings() == 0);
    }
}
