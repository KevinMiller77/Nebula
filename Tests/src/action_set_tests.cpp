#include <doctest/doctest.h>

#include <Actions/ActionSet.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Ref<ActionSet> LoadSet(const TempFolder& folder, const std::string& data) {
        AssetTypes::RegisterEngineTypes();
        REQUIRE(SaveFile(folder / "World.thebble", "Thebble: 1\nType: ActionSet\nTypeVersion: 1\nId: 11111111-1111-4111-8111-111111111111\nCodeName: World\nData:\n" + data));

        return AssetFile::Load<ActionSet>(folder / "World.thebble");
    }
}

TEST_SUITE("ActionSet") {
    TEST_CASE("A set comes back from its file as it was") {
        AssetTypes::RegisterEngineTypes();
        TempFolder folder;

        ActionSet world;
        world.SetBlocks(ActionBlocks::Everything);
        world.Add({ "Move", ActionKind::Axis2D, { ActionInput::Axis2D(KeyCode::W, KeyCode::S, KeyCode::A, KeyCode::D), GamepadCode::LeftStick } });
        world.Add({ "Attack", { KeyCode::Space, MouseCode::ButtonLeft } });
        world.Add({ "Zoom", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E), MouseCode::Wheel } });
        world.Add({ "Later" });
        world.Add({ "Eat", { KeyCode::E }, ActionWhen::Hold(0.5f) });
        world.Add({ "Jab", { KeyCode::F }, ActionWhen::Tap(0.2f) });
        world.Add({ "Dash", { KeyCode::G }, ActionWhen::DoubleTap(0.3f) });
        world.Add({ "Browse", ActionKind::Axis, { ActionInput::Axis(KeyCode::Up, KeyCode::Down) }, ActionWhen::Repeat(0.5f, 0.1f) });
        world.Add({ "Sprint", { KeyCode::LeftShift }, ActionWhen::Toggle() });
        CHECK(world.FindProblems().empty());
        REQUIRE(AssetFile::Save(world, folder / "World.thebble"));

        Ref<ActionSet> loaded = AssetFile::Load<ActionSet>(folder / "World.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetBlocks() == ActionBlocks::Everything);

        const std::vector<Action>& actions = loaded->GetActions();
        REQUIRE(actions.size() == 9);

        for (size_t i = 0; i < actions.size(); i++) {
            const Action& saved = world.GetActions()[i];
            CHECK(actions[i].Name == saved.Name);
            CHECK(actions[i].Kind == saved.Kind);
            CHECK(actions[i].When.Rule == saved.When.Rule);
            CHECK(actions[i].When.Seconds == saved.When.Seconds);
            CHECK(actions[i].When.Every == saved.When.Every);
            REQUIRE(actions[i].Inputs.size() == saved.Inputs.size());

            for (size_t input = 0; input < saved.Inputs.size(); input++)
                CHECK(actions[i].Inputs[input].Codes == saved.Inputs[input].Codes);
        }
    }

    TEST_CASE("Two actions with one name get a number, and one without gets a name") {
        ActionSet set;
        set.Add({ "Jump" });
        set.Add({ "Jump" });
        set.Add({ "" });

        CHECK(set.GetActions()[1].Name == "Jump1");
        CHECK(set.GetActions()[2].Name == "Action");
    }

    TEST_CASE("An action without a name in the file gets one") {
        TempFolder folder;
        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n    - Inputs: [Key.E]\n    - Name:\n    - Name: Attack\n");
        REQUIRE(set);
        REQUIRE(set->GetActions().size() == 3);
        CHECK(set->GetActions()[0].Name == "Action");
        CHECK(set->GetActions()[1].Name == "Action1");
        CHECK(set->GetActions()[2].Name == "Attack");
    }

    TEST_CASE("Inputs that are unknown or don't fit are problems, and are kept") {
        TempFolder folder;
        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n"
                                             "    - Name: Attack\n      Inputs: [Key.Spcae, Key.E, Pad.LeftStick]\n"
                                             "    - Name: Move\n      Kind: Axis2D\n      Inputs: [Key.W]\n");
        REQUIRE(set);

        std::vector<std::string> problems = set->FindProblems();
        REQUIRE(problems.size() == 3);
        CHECK(problems[0] == "Attack: Key.Spcae isn't an input. Did you mean Key.Space?");

        REQUIRE(AssetFile::Save(*set, folder / "World.thebble"));
        std::string text;
        REQUIRE(LoadFile(folder / "World.thebble", text));
        CHECK(text.find("Key.Spcae") != std::string::npos);
    }

    TEST_CASE("The side of an axis that doesn't fit is named") {
        ActionSet set;
        set.Add({ "Zoom", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, MouseCode::Wheel) } });
        CHECK(set.FindProblems() == std::vector<std::string> { "Zoom: Mouse.Wheel doesn't fit an action of the kind Axis" });
    }

    TEST_CASE("A rule that doesn't fit the kind or has no time is a problem, and is kept") {
        TempFolder folder;
        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n"
                                             "    - {Name: Move, Kind: Axis2D, When: {Hold: 0.5}}\n"
                                             "    - {Name: Jab, When: {Tap: 0}}\n"
                                             "    - {Name: Eat, When: Hold}\n"
                                             "    - {Name: Attack, When: Press}\n");
        REQUIRE(set);
        CHECK(set->FindProblems() == std::vector<std::string> { "Move: Hold doesn't fit an action of the kind Axis2D", "Jab: Tap needs a time above zero",
                                                                "Eat: Hold needs a time above zero" });

        REQUIRE(AssetFile::Save(*set, folder / "World.thebble"));
        CHECK(AssetFile::Load<ActionSet>(folder / "World.thebble")->GetActions()[0].When.Rule == ActionRule::Hold);
    }

    TEST_CASE("A rule that can't be read is reported with its action, and the rest of the set works") {
        TempFolder folder;
        ErrorLog log;
        std::string expected;
        std::string when;

        SUBCASE("Misspelled") {
            when = "{Hodl: 0.5}";
            expected = "Eat: Hodl isn't known here. Did you mean Hold?";
        }
        SUBCASE("No number") {
            when = "{Hold: long}";
            expected = "Eat: Hold needs a time above zero";
        }
        SUBCASE("One number for Repeat") {
            when = "{Repeat: 0.1}";
            expected = "Eat: Repeat needs Delay and Every, both above zero";
        }
        SUBCASE("Repeat without Delay") {
            when = "{Repeat: {Every: 0.1}}";
            expected = "Eat: Repeat needs Delay and Every, both above zero";
        }
        SUBCASE("Repeat without Every") {
            when = "{Repeat: {Delay: 0.5}}";
            expected = "Eat: Repeat needs Delay and Every, both above zero";
        }
        SUBCASE("Two numbers for Hold") {
            when = "{Hold: {Delay: 0.5, Every: 0.1}}";
            expected = "Eat: Hold needs a time above zero";
        }
        SUBCASE("None") {
            when = "{}";
            expected = "Eat: When has 0 rules, but an action has one";
        }
        SUBCASE("Two") {
            when = "{Hold: 0.5, Tap: 0.2}";
            expected = "Eat: When has 2 rules, but an action has one";
        }

        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n    - {Name: Eat, When: " + when + "}\n    - {Name: Jab, When: {Tap: 0.2}}\n");
        REQUIRE(set);
        CHECK(set->GetActions()[1].When.Rule == ActionRule::Tap);

        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find(expected) != std::string::npos);
    }

    TEST_CASE("Delay and Every are read from the file as they are written") {
        TempFolder folder;
        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n    - {Name: Browse, When: {Repeat: {Delay: 0.5, Every: 0.1}}}\n");
        REQUIRE(set);
        CHECK(set->GetActions()[0].When.Seconds == 0.5f);
        CHECK(set->GetActions()[0].When.Every == 0.1f);
    }

    TEST_CASE("An empty rule in the file is no rule") {
        TempFolder folder;
        ErrorLog log;
        Ref<ActionSet> set = LoadSet(folder, "  Actions:\n    - Name: Attack\n      When:\n");
        REQUIRE(set);
        CHECK(set->GetActions()[0].When.Rule == ActionRule::Press);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("A file with a broken kind or half an axis isn't a set") {
        TempFolder folder;
        CHECK_FALSE(LoadSet(folder, "  Actions:\n    - Name: Attack\n      Kind: Buton\n"));
        CHECK_FALSE(LoadSet(folder, "  Actions:\n    - Name: Move\n      Kind: Axis2D\n      Inputs:\n        - { Up: Key.W }\n"));
    }
}
