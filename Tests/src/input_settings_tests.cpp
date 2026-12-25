#include <doctest/doctest.h>

#include <limits>

#include <Actions/Actions.h>
#include <Actions/ActionStack.h>
#include <Core/InputSettings.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>

#include "error_log.h"

using namespace Thane;

namespace {
    struct UsedSettings {
        explicit UsedSettings(const InputSettings& settings) { InputSettings::Use(settings); }
        ~UsedSettings() { InputSettings::Use({}); }
    };
}

TEST_SUITE("InputSettings") {
    TEST_CASE("A game chooses where each trigger presses, and the others stay as they are") {
        InputSettings settings;
        settings.PressPoints[GamepadCode::RightTrigger] = { 0.1f, 0.05f };
        UsedSettings used(settings);

        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Shoot", { GamepadCode::RightTrigger } });
        set->Add({ "Block", { GamepadCode::LeftTrigger } });

        ActionStack stack;
        stack.Push(set);
        stack.SetInput(GamepadCode::RightTrigger, { 0.1f, 0.0f });
        stack.SetInput(GamepadCode::LeftTrigger, { 0.49f, 0.0f });
        CHECK(stack.Find("Shoot")->IsGoingOn);
        CHECK_FALSE(stack.Find("Block")->IsGoingOn);

        stack.SetInput(GamepadCode::RightTrigger, { 0.06f, 0.0f });
        CHECK(stack.Find("Shoot")->IsGoingOn);

        stack.SetInput(GamepadCode::RightTrigger, { 0.04f, 0.0f });
        CHECK_FALSE(stack.Find("Shoot")->IsGoingOn);
    }

    TEST_CASE("A game chooses the dead zone of each stick, and can have none") {
        InputSettings settings;
        settings.DeadZones[GamepadCode::LeftStick] = { 0.0f, 0.0f, 1.0f };
        settings.DeadZones[GamepadCode::RightStick] = { 0.3f, 0.4f, 0.8f };

        DeadZone none = settings.GetDeadZone(GamepadCode::LeftStick);
        CHECK(none.RemoveFrom({ 0.01f, 0.0f }, false) == Vec2f(0.01f, 0.0f));
        CHECK(none.RemoveFrom({ 0.0f, 0.0f }, true) == Vec2f(0.0f, 0.0f));

        DeadZone wide = settings.GetDeadZone(GamepadCode::RightStick);
        CHECK(wide.RemoveFrom({ 0.39f, 0.0f }, false) == Vec2f(0.0f, 0.0f));
        CHECK(wide.RemoveFrom({ 0.55f, 0.0f }, false).X == doctest::Approx(0.5f));
        CHECK(wide.RemoveFrom({ 0.31f, 0.0f }, true).X > 0.0f);
        CHECK(wide.RemoveFrom({ 0.3f, 0.0f }, true) == Vec2f(0.0f, 0.0f));
        CHECK(wide.RemoveFrom({ 0.0f, 0.81f }, false).Y == doctest::Approx(1.0f));

        CHECK(settings.GetDeadZone(GamepadCode::RightTrigger).MovesFrom == DeadZone().MovesFrom);
    }

    TEST_CASE("A stick that a layer took is at rest where the game says so") {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Look", ActionKind::Axis2D, { GamepadCode::RightStick } });
        Actions::Reset();
        Actions::Push(set);

        InputSettings settings;
        settings.DeadZones[GamepadCode::RightStick] = { 0.4f, 0.5f, 1.0f };
        UsedSettings used(settings);

        GamepadInputEvent taken(0, GamepadCode::RightStick, Vec2f(1.0f, 0.0f));
        taken.Handle();
        Actions::OnEvent(taken);

        GamepadInputEvent push(0, GamepadCode::RightStick, Vec2f(1.0f, 0.0f));
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK_FALSE(Actions::IsHeld("Look"));

        GamepadInputEvent rest(0, GamepadCode::RightStick, Vec2f(0.35f, 0.0f));
        Actions::OnEvent(rest);
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::IsHeld("Look"));

        Actions::Reset();
    }

    TEST_CASE("Actions use the dead zone of the game, from the moment it changes") {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Look", ActionKind::Axis2D, { GamepadCode::RightStick } });
        Actions::Reset();
        Actions::Push(set);

        InputSettings settings;
        settings.DeadZones[GamepadCode::RightStick] = { 0.4f, 0.5f, 1.0f };
        UsedSettings used(settings);

        GamepadInputEvent push(0, GamepadCode::RightStick, Vec2f(0.45f, 0.0f));
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK_FALSE(Actions::IsHeld("Look"));

        InputSettings::Use({});
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::IsHeld("Look"));

        Actions::Reset();
    }

    TEST_CASE("One side of a stick has the dead zone of its stick, until the game gives it one") {
        Ref<ActionSet> car = CreateRef<ActionSet>();
        car->Add({ "Steer", ActionKind::Axis, { GamepadCode::LeftStickX } });
        Actions::Reset();
        Actions::Push(car);

        InputSettings settings;
        settings.DeadZones[GamepadCode::LeftStick] = { 0.4f, 0.5f, 1.0f };
        UsedSettings used(settings);

        GamepadInputEvent push(0, GamepadCode::LeftStick, Vec2f(0.3f, 0.0f));
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis("Steer") == 0.0f);

        settings.DeadZones[GamepadCode::LeftStickX] = { 0.0f, 0.0f, 1.0f };
        InputSettings::Use(settings);
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis("Steer") == doctest::Approx(0.3f));

        Actions::Reset();
    }

    TEST_CASE("One side of a stick does nothing without the focus, however small its own dead zone is") {
        Ref<ActionSet> car = CreateRef<ActionSet>();
        car->Add({ "Steer", ActionKind::Axis, { GamepadCode::LeftStickX } });
        Actions::Reset();
        Actions::Push(car);

        InputSettings settings;
        settings.DeadZones[GamepadCode::LeftStickX] = { 0.0f, 0.0f, 1.0f };
        UsedSettings used(settings);

        Actions::SetFocus(false);
        GamepadInputEvent push(0, GamepadCode::LeftStick, Vec2f(0.09f, 0.0f));
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis("Steer") == 0.0f);

        Actions::SetFocus(true);
        Actions::OnEvent(push);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis("Steer") == doctest::Approx(0.09f));

        Actions::Reset();
    }

    TEST_CASE("A game can go on hearing the gamepad without the focus, but not the keys") {
        Ref<ActionSet> car = CreateRef<ActionSet>();
        car->Add({ "Drive", ActionKind::Axis2D, { GamepadCode::LeftStick } });
        car->Add({ "Honk", { KeyCode::H, GamepadCode::East } });
        car->Add({ "Brake", { KeyCode::Space, GamepadCode::South } });
        Actions::Reset();
        Actions::Push(car);

        InputSettings settings;
        settings.GamepadWithoutFocus = true;
        UsedSettings used(settings);

        GamepadInputEvent push(0, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        GamepadInputEvent brake(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        KeyPressedEvent brakeKey((int)KeyCode::Space, 0);
        KeyPressedEvent honk((int)KeyCode::H, 0);
        for (Event* event : std::initializer_list<Event*> { &push, &brake, &brakeKey, &honk })
            Actions::OnEvent(*event);
        Actions::Update(0.1f);

        Actions::SetFocus(false);
        Actions::Update(0.1f);
        CHECK(Actions::WasCanceled("Honk"));
        CHECK(Actions::IsHeld("Brake"));
        CHECK_FALSE(Actions::WasStarted("Drive"));
        CHECK(Actions::GetAxis2D("Drive").X == 1.0f);

        GamepadInputEvent honkPad(0, GamepadCode::East, Vec2f(1.0f, 0.0f));
        Actions::OnEvent(honkPad);
        Actions::Update(0.1f);
        CHECK(Actions::WasTriggered("Honk"));

        Actions::Reset();
    }

    TEST_CASE("What a still gamepad holds is canceled when the game stops hearing it") {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Drive", ActionKind::Axis2D, { GamepadCode::LeftStick } });
        set->Add({ "Dodge", { GamepadCode::South }, ActionWhen::Tap(5.0f) });
        set->Add({ "Sprint", { GamepadCode::North }, ActionWhen::Toggle() });

        InputSettings settings;
        settings.GamepadWithoutFocus = true;

        GamepadInputEvent push(0, GamepadCode::LeftStick, Vec2f(1.0f, 0.0f));
        GamepadInputEvent dodge(0, GamepadCode::South, Vec2f(1.0f, 0.0f));
        GamepadInputEvent sprint(0, GamepadCode::North, Vec2f(1.0f, 0.0f));
        GamepadInputEvent letGo(0, GamepadCode::South, Vec2f(0.0f, 0.0f));

        for (bool isMinimized : { false, true }) {
            UsedSettings used(settings);
            Actions::Reset();
            Actions::Push(set);
            Actions::SetFocus(false);
            for (Event* event : std::initializer_list<Event*> { &push, &dodge, &sprint })
                Actions::OnEvent(*event);
            Actions::Update(0.1f);
            CHECK(Actions::IsHeld("Sprint"));

            if (isMinimized)
                Actions::SetMinimized(true);
            else
                InputSettings::Use({});

            Actions::OnEvent(letGo);
            Actions::OnEvent(dodge);
            Actions::OnEvent(letGo);
            Actions::Update(0.1f);
            for (const char* name : { "Drive", "Dodge", "Sprint" }) {
                CHECK(Actions::WasCanceled(name));
                CHECK_FALSE(Actions::WasTriggered(name));
                CHECK_FALSE(Actions::IsHeld(name));
            }
        }

        Actions::Reset();
    }

    TEST_CASE("Without the focus, keys and mouse let go of an action that the gamepad goes on with") {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Move", ActionKind::Axis2D, { ActionInput::Axis2D(KeyCode::W, KeyCode::S, KeyCode::A, KeyCode::D), GamepadCode::LeftStick } });
        set->Add({ "Look", ActionKind::Axis2D, { MouseCode::Move } });
        set->Add({ "Attack", { MouseCode::ButtonLeft } });
        set->Add({ "Sprint", { KeyCode::E, GamepadCode::North }, ActionWhen::Toggle() });
        set->Add({ "Crouch", { KeyCode::C, GamepadCode::East }, ActionWhen::Toggle() });
        Actions::Reset();
        Actions::Push(set);

        InputSettings settings;
        settings.GamepadWithoutFocus = true;
        UsedSettings used(settings);

        KeyPressedEvent right((int)KeyCode::D, 0);
        KeyPressedEvent sprint((int)KeyCode::E, 0);
        KeyReleasedEvent sprintReleased((int)KeyCode::E);
        MouseButtonPressedEvent attack(MouseCode::ButtonLeft);
        GamepadInputEvent crouch(0, GamepadCode::East, Vec2f(1.0f, 0.0f));
        GamepadInputEvent crouchReleased(0, GamepadCode::East, Vec2f(0.0f, 0.0f));
        for (Event* event : std::initializer_list<Event*> { &right, &sprint, &sprintReleased, &attack, &crouch, &crouchReleased })
            Actions::OnEvent(*event);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis2D("Move").X == 1.0f);
        CHECK(Actions::IsHeld("Sprint"));

        Actions::SetFocus(false);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis2D("Move").X == 0.0f);
        CHECK(Actions::WasCanceled("Attack"));
        CHECK(Actions::WasCanceled("Sprint"));
        CHECK(Actions::IsHeld("Crouch"));

        GamepadInputEvent left(0, GamepadCode::LeftStick, Vec2f(-1.0f, 0.0f));
        MouseMovedEvent from(Vec2f(0.0f, 0.0f));
        MouseMovedEvent to(Vec2f(50.0f, 0.0f));
        for (Event* event : std::initializer_list<Event*> { &left, &from, &to })
            Actions::OnEvent(*event);
        Actions::Update(0.1f);
        CHECK(Actions::GetAxis2D("Move").X == -1.0f);
        CHECK(Actions::GetAxis2D("Look").X == 0.0f);

        Actions::OnEvent(attack);
        Actions::SetFocus(true);
        Actions::Update(0.1f);
        CHECK(Actions::IsHeld("Attack"));

        Actions::Reset();
    }

    TEST_CASE("Dead zones that can't work are errors") {
        for (const DeadZone& wrong : { DeadZone { -0.1f, 0.2f, 0.9f }, DeadZone { 0.3f, 0.2f, 0.9f }, DeadZone { 0.1f, 0.9f, 0.9f }, DeadZone { 0.1f, 0.2f, 1.1f } }) {
            InputSettings settings;
            settings.DeadZones[GamepadCode::LeftStick] = wrong;
            CHECK_FALSE(InputSettings::Use(settings));
        }

        InputSettings settings;
        settings.DeadZones[KeyCode::W] = {};
        CHECK_FALSE(InputSettings::Use(settings));
    }

    TEST_CASE("A game chooses how far to a side a stick must be to repeat anew") {
        InputSettings settings;
        settings.AxisSide = { 0.9f, 0.8f };
        UsedSettings used(settings);

        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->Add({ "Step", ActionKind::Axis2D, { GamepadCode::LeftStick }, ActionWhen::Repeat(0.5f, 0.1f) });

        ActionStack stack;
        stack.Push(set);
        stack.SetInput(GamepadCode::LeftStick, { 0.95f, 0.0f });
        stack.TakeMoments();

        stack.SetInput(GamepadCode::LeftStick, { 0.0f, 0.85f });
        CHECK(stack.TakeMoments().empty());

        stack.SetInput(GamepadCode::LeftStick, { 0.95f, 0.0f });
        stack.TakeMoments();
        stack.SetInput(GamepadCode::LeftStick, { 0.0f, 0.95f });
        CHECK(stack.TakeMoments().size() == 1);
    }

    TEST_CASE("Press points that can't work are errors, and the ones before stay") {
        InputSettings good;
        good.PressPoints[GamepadCode::RightTrigger] = { 0.3f, 0.2f };
        UsedSettings used(good);

        float notANumber = std::numeric_limits<float>::quiet_NaN();
        for (const PressPoint& wrong : { PressPoint { 0.5f, 0.0f }, PressPoint { 0.3f, 0.4f }, PressPoint { 1.1f, 0.4f }, PressPoint { notANumber, 0.4f } }) {
            ErrorLog log;
            InputSettings settings;
            settings.PressPoints[GamepadCode::RightTrigger] = wrong;
            CHECK_FALSE(InputSettings::Use(settings));
            CHECK(log.Errors.size() == 1);

            settings.PressPoints.clear();
            settings.AxisSide = wrong;
            CHECK_FALSE(InputSettings::Use(settings));
        }

        ErrorLog log;
        InputSettings settings;
        settings.PressPoints[GamepadCode::LeftStick] = {};
        CHECK_FALSE(InputSettings::Use(settings));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("Pad.LeftStick") != std::string::npos);

        CHECK(InputSettings::GetCurrent().GetPressPoint(GamepadCode::RightTrigger).PressedFrom == 0.3f);
    }
}
