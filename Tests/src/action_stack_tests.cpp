#include <doctest/doctest.h>

#include <Actions/ActionStack.h>

#include "test_keys.h"

using namespace Thane;

namespace {
    const Vec2f s_Down = { 1.0f, 0.0f };
    const Vec2f s_Up = { 0.0f, 0.0f };

    Ref<ActionSet> MakeWorld() {
        Ref<ActionSet> world = CreateRef<ActionSet>();
        world->SetCodeName("World");
        world->Add({ "Move", ActionKind::Axis2D, { TestKeys::WASD, TestKeys::Arrows, GamepadCode::LeftStick } });
        world->Add({ "Attack", { KeyCode::Space, MouseCode::ButtonLeft } });
        world->Add({ "Zoom", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E) } });

        return world;
    }

    Ref<ActionSet> MakeSet(const std::string& name, const Action& action, ActionBlocks blocks = ActionBlocks::SameInputs) {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetCodeName(name);
        set->SetBlocks(blocks);
        set->Add(action);

        return set;
    }

    bool IsHeld(const ActionStack& stack, const std::string& name) {
        return stack.Find(name)->Value != s_Up;
    }
}

TEST_SUITE("ActionStack") {
    TEST_CASE("Keys add up to a value that is never longer than one") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(KeyCode::W, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));

        stack.SetInput(KeyCode::Right, s_Down);
        CHECK(stack.Find("Move")->Value.X == doctest::Approx(0.7071f));
        CHECK(stack.Find("Move")->Value.Y == doctest::Approx(0.7071f));

        stack.SetInput(KeyCode::A, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));

        stack.SetInput(KeyCode::Q, s_Down);
        CHECK(stack.Find("Zoom")->Value == Vec2f(-1.0f, 0.0f));
    }

    TEST_CASE("The stronger of keys and stick wins") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(GamepadCode::LeftStick, { 0.0f, -0.5f });
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, -0.5f));

        stack.SetInput(KeyCode::D, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(1.0f, 0.0f));
    }

    TEST_CASE("A button is held until its last input is let go") {
        ActionStack stack;
        stack.Push(MakeWorld());

        stack.SetInput(KeyCode::Space, s_Down);
        stack.SetInput(MouseCode::ButtonLeft, s_Down);
        stack.SetInput(KeyCode::Space, s_Up);
        CHECK(IsHeld(stack, "Attack"));

        stack.SetInput(MouseCode::ButtonLeft, s_Up);
        CHECK_FALSE(IsHeld(stack, "Attack"));
    }

    TEST_CASE("A set that uses one side of a stick or d-pad keeps all of it from the sets below") {
        const std::vector<std::vector<GamepadCode>> groups = {
            { GamepadCode::LeftStick, GamepadCode::LeftStickX, GamepadCode::LeftStickY },
            { GamepadCode::RightStick, GamepadCode::RightStickX, GamepadCode::RightStickY },
            { GamepadCode::DPad, GamepadCode::DPadUp, GamepadCode::DPadDown, GamepadCode::DPadLeft, GamepadCode::DPadRight }
        };

        auto getKind = [](GamepadCode input) {
            return ActionInput(input).Fits(ActionKind::Button) ? ActionKind::Button : ActionInput(input).Fits(ActionKind::Axis) ? ActionKind::Axis : ActionKind::Axis2D;
        };

        for (const std::vector<GamepadCode>& group : groups) {
            for (GamepadCode above : group) {
                for (GamepadCode below : group) {
                    ActionStack stack;
                    stack.Push(MakeSet("World", { "Below", getKind(below), { below } }));
                    stack.SetInput(below, s_Down);
                    CHECK(IsHeld(stack, "Below"));

                    stack.Push(MakeSet("Menu", { "Above", getKind(above), { above } }));
                    CHECK_FALSE(IsHeld(stack, "Below"));
                }
            }
        }
    }

    TEST_CASE("A trigger that shakes at half way presses a button once") {
        ActionStack stack;
        stack.Push(MakeSet("Car", { "Horn", { GamepadCode::RightTrigger } }));

        stack.SetInput(GamepadCode::RightTrigger, { 0.49f, 0.0f });
        CHECK_FALSE(IsHeld(stack, "Horn"));

        stack.SetInput(GamepadCode::RightTrigger, { 0.5f, 0.0f });
        stack.SetInput(GamepadCode::RightTrigger, { 0.45f, 0.0f });
        CHECK(IsHeld(stack, "Horn"));
        CHECK(stack.TakeMoments().size() == 2);

        stack.SetInput(GamepadCode::RightTrigger, { 0.39f, 0.0f });
        CHECK_FALSE(IsHeld(stack, "Horn"));
    }

    TEST_CASE("A stick that shakes between two sides repeats once") {
        ActionStack stack;
        stack.Push(MakeSet("Menu", { "Step", ActionKind::Axis2D, { GamepadCode::LeftStick }, ActionWhen::Repeat(0.5f, 0.1f) }));

        stack.SetInput(GamepadCode::LeftStick, { 0.7f, 0.0f });
        stack.TakeMoments();

        stack.SetInput(GamepadCode::LeftStick, { 0.7f, 0.51f });
        CHECK(stack.TakeMoments().size() == 1);

        for (float up : { 0.45f, 0.51f, 0.45f, 0.51f })
            stack.SetInput(GamepadCode::LeftStick, { 0.7f, up });
        CHECK(stack.TakeMoments().empty());

        stack.SetInput(GamepadCode::LeftStick, { 0.7f, 0.3f });
        stack.SetInput(GamepadCode::LeftStick, { 0.7f, 0.51f });
        CHECK(stack.TakeMoments().size() == 1);
    }

    TEST_CASE("Two triggers make one axis with every amount between, like gas and brake") {
        ActionStack stack;
        stack.Push(MakeSet("Car", { "Drive", ActionKind::Axis, { ActionInput::Axis(GamepadCode::LeftTrigger, GamepadCode::RightTrigger) } }));

        stack.SetInput(GamepadCode::RightTrigger, { 0.25f, 0.0f });
        CHECK(stack.Find("Drive")->Value == Vec2f(0.25f, 0.0f));

        stack.SetInput(GamepadCode::RightTrigger, { 0.75f, 0.0f });
        CHECK(stack.Find("Drive")->Value == Vec2f(0.75f, 0.0f));

        stack.SetInput(GamepadCode::LeftTrigger, { 0.5f, 0.0f });
        CHECK(stack.Find("Drive")->Value == Vec2f(0.25f, 0.0f));

        stack.SetInput(GamepadCode::RightTrigger, { 0.0f, 0.0f });
        CHECK(stack.Find("Drive")->Value == Vec2f(-0.5f, 0.0f));
    }

    TEST_CASE("A set pushed twice is on once") {
        Ref<ActionSet> world = MakeWorld();

        ActionStack stack;
        stack.Push(world);
        stack.Push(world);
        CHECK(stack.Find("Attack") != nullptr);

        stack.Pop(world);
        stack.Pop(world);
        CHECK(stack.Find("Attack") == nullptr);
    }

    TEST_CASE("A set keeps its own inputs, everything or nothing from the ones below") {
        ActionStack stack;
        stack.Push(MakeWorld());

        SUBCASE("Its own") {
            stack.Push(MakeSet("Fishing", { "Cast", { KeyCode::A, MouseCode::ButtonLeft } }));
            stack.SetInput(MouseCode::ButtonLeft, s_Down);
            stack.SetInput(KeyCode::A, s_Down);
            stack.SetInput(KeyCode::W, s_Down);

            CHECK(IsHeld(stack, "Cast"));
            CHECK_FALSE(IsHeld(stack, "Attack"));
            CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));
        }

        SUBCASE("Everything") {
            stack.Push(MakeSet("Menu", { "Accept", { KeyCode::Enter } }, ActionBlocks::Everything));
            stack.SetInput(KeyCode::Space, s_Down);
            stack.SetInput(KeyCode::W, s_Down);

            CHECK_FALSE(IsHeld(stack, "Attack"));
            CHECK_FALSE(IsHeld(stack, "Move"));
        }

        SUBCASE("Nothing") {
            stack.Push(MakeSet("Debug", { "Fly", { KeyCode::Space } }, ActionBlocks::Nothing));
            stack.SetInput(KeyCode::Space, s_Down);

            CHECK(IsHeld(stack, "Fly"));
            CHECK(IsHeld(stack, "Attack"));
        }
    }

    TEST_CASE("An action in two sets counts only in the upper one") {
        Ref<ActionSet> boat = MakeSet("Boat", { "Move", ActionKind::Axis2D, { TestKeys::IJKL } });

        ActionStack stack;
        stack.Push(MakeWorld());
        stack.Push(boat);
        stack.SetInput(KeyCode::W, s_Down);
        CHECK_FALSE(IsHeld(stack, "Move"));
        CHECK(stack.TakeMoments().empty());

        stack.SetInput(KeyCode::L, s_Down);
        CHECK(stack.Find("Move")->Value == Vec2f(1.0f, 0.0f));
        CHECK(stack.TakeMoments().size() == 2);

        stack.Pop(boat);
        CHECK(stack.Find("Move")->Value == Vec2f(0.0f, 1.0f));
    }

    TEST_CASE("A button in two sets doesn't start in the lower one when the upper one goes") {
        Ref<ActionSet> boat = MakeSet("Boat", { "Attack", { KeyCode::F } });

        ActionStack stack;
        stack.Push(MakeWorld());

        SUBCASE("Pressed while the upper one was on") {
            stack.Push(boat);
            stack.SetInput(KeyCode::Space, s_Down);
        }

        SUBCASE("Held since before the upper one came on") {
            stack.SetInput(KeyCode::Space, s_Down);
            stack.Push(boat);
        }

        CHECK_FALSE(IsHeld(stack, "Attack"));

        stack.Pop(boat);
        CHECK_FALSE(IsHeld(stack, "Attack"));
    }

    TEST_CASE("After a menu closes, a held axis counts and a held button waits for a new press") {
        Ref<ActionSet> menu = MakeSet("Menu", { "Accept", { KeyCode::Enter } }, ActionBlocks::Everything);

        ActionStack stack;
        stack.Push(MakeWorld());
        stack.SetInput(KeyCode::W, s_Down);
        stack.SetInput(KeyCode::Space, s_Down);

        stack.Push(menu);
        CHECK_FALSE(IsHeld(stack, "Move"));
        CHECK_FALSE(IsHeld(stack, "Attack"));

        stack.Pop(menu);
        CHECK(IsHeld(stack, "Move"));
        CHECK_FALSE(IsHeld(stack, "Attack"));

        stack.SetInput(KeyCode::Space, s_Up);
        stack.SetInput(KeyCode::Space, s_Down);
        CHECK(IsHeld(stack, "Attack"));
    }

    TEST_CASE("A swap keeps the place, and refuses sets that are in the wrong state") {
        Ref<ActionSet> world = MakeWorld();
        Ref<ActionSet> boat = MakeSet("Boat", { "Anchor", { KeyCode::Space } });
        Ref<ActionSet> top = MakeSet("Fishing", { "Cast", { KeyCode::Space } });

        ActionStack stack;
        stack.Push(world);
        stack.Push(top);
        stack.Swap(world, boat);
        stack.SetInput(KeyCode::Space, s_Down);

        CHECK(stack.Find("Move") == nullptr);
        CHECK(IsHeld(stack, "Cast"));
        CHECK_FALSE(IsHeld(stack, "Anchor"));

        stack.Swap(world, MakeWorld());
        stack.Swap(boat, top);
        CHECK(stack.Find("Anchor") != nullptr);
        CHECK(stack.Find("Move") == nullptr);
    }

    TEST_CASE("Pushing a set again moves it to the top") {
        Ref<ActionSet> fishing = MakeSet("Fishing", { "Cast", { KeyCode::Space } });

        ActionStack stack;
        stack.Push(fishing);
        stack.Push(MakeWorld());
        stack.Push(fishing);
        stack.SetInput(KeyCode::Space, s_Down);

        CHECK(IsHeld(stack, "Cast"));
        CHECK_FALSE(IsHeld(stack, "Attack"));

        stack.Pop(fishing);
        CHECK(stack.Find("Cast") == nullptr);
    }

    TEST_CASE("Releasing everything means a held key must be pressed again") {
        ActionStack stack;
        stack.Push(MakeWorld());
        stack.SetInput(KeyCode::Space, s_Down);
        stack.SetInput(KeyCode::W, s_Down);

        stack.ReleaseInputs();
        CHECK_FALSE(IsHeld(stack, "Attack"));
        CHECK_FALSE(IsHeld(stack, "Move"));

        stack.SetInput(KeyCode::Space, s_Down);
        CHECK(IsHeld(stack, "Attack"));
    }

    TEST_CASE("Every start has one end, and ends come before starts") {
        ActionStack stack;
        Ref<ActionSet> world = MakeWorld();
        Ref<ActionSet> boat = MakeSet("Boat", { "Move", ActionKind::Axis2D, { TestKeys::WASD } });

        auto takeMoments = [&] {
            std::vector<ActionMoment> moments;
            for (const ActionEvent& event : stack.TakeMoments())
                moments.push_back(event.Moment);
            return moments;
        };

        stack.Push(world);
        stack.SetInput(KeyCode::W, s_Down);
        CHECK(takeMoments() == std::vector { ActionMoment::Started, ActionMoment::Triggered });

        stack.SetInput(KeyCode::D, s_Down);
        CHECK(takeMoments().empty());

        stack.Swap(world, boat);
        CHECK(takeMoments() == std::vector { ActionMoment::Canceled, ActionMoment::Started, ActionMoment::Triggered });

        stack.ReleaseInputs();
        CHECK(takeMoments() == std::vector { ActionMoment::Canceled });
    }

    TEST_CASE("While all is blocked nothing counts, also not in a set that is pushed then") {
        ActionStack stack;
        stack.Push(MakeWorld());
        stack.SetInput(KeyCode::W, s_Down);
        stack.SetInput(KeyCode::Space, s_Down);
        stack.TakeMoments();

        int transition = 0, cutscene = 0;
        stack.Block(&cutscene);
        stack.Block(&transition);
        std::vector<ActionEvent> moments = stack.TakeMoments();
        REQUIRE(moments.size() == 2);
        CHECK(moments[0].Moment == ActionMoment::Canceled);
        CHECK(moments[1].Moment == ActionMoment::Canceled);

        stack.Push(MakeSet("Boat", { "Row", { KeyCode::R } }));
        stack.SetInput(KeyCode::R, s_Down);
        CHECK_FALSE(IsHeld(stack, "Row"));

        stack.Unblock(&transition);
        CHECK_FALSE(IsHeld(stack, "Move"));

        stack.Unblock(&cutscene);
        CHECK(IsHeld(stack, "Move"));
        CHECK_FALSE(IsHeld(stack, "Attack"));
        CHECK_FALSE(IsHeld(stack, "Row"));

        stack.SetInput(KeyCode::R, s_Up);
        stack.SetInput(KeyCode::R, s_Down);
        CHECK(IsHeld(stack, "Row"));
    }
}
