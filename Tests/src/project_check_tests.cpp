#include <doctest/doctest.h>

#include <Asset/AssetTypes.h>
#include <ProjectCheck.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    constexpr char s_TreeID[]    = "11111111-1111-4111-8111-111111111111";
    constexpr char s_ShaderID[]  = "22222222-2222-4222-8222-222222222222";
    constexpr char s_MissingID[] = "33333333-3333-4333-8333-333333333333";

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

        void AddWind(const std::string& values) {
            Add("Wind.thebble", "Shader", s_ShaderID, "  Source: Wind\n  .metal:\n    CodeHash: a\n    Parameters:\n      Speed: Float\n");
            Add("Sway.thebble", "Material", s_TreeID, std::string("  Shader: ") + s_ShaderID + "\n" + values);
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

    TEST_CASE("An action no gamepad can reach is a warning and not a problem") {
        Camp camp;
        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape]}\n");
        CHECK(camp.CountWarnings() == 1);
        CHECK(camp.Check() == 0);

        camp.Add("World.thebble", "ActionSet", s_TreeID, "  Actions:\n    - {Name: Pause, Inputs: [Key.Escape, Pad.Start]}\n");
        CHECK(camp.CountWarnings() == 0);
    }
}
