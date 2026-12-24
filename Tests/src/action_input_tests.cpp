#include <doctest/doctest.h>

#include <Actions/ActionInput.h>

#include "test_keys.h"

using namespace Thane;

TEST_SUITE("ActionInput") {
    TEST_CASE("Each kind of action takes the inputs that can give its value") {
        ActionInput zoomKeys = ActionInput::Axis(KeyCode::Q, KeyCode::E);

        for (const ActionInput& input : { ActionInput(KeyCode::E), ActionInput(MouseCode::WheelUp), ActionInput(GamepadCode::LeftTrigger) })
            CHECK(input.Fits(ActionKind::Button));
        for (const ActionInput& input : { TestKeys::WASD, zoomKeys, ActionInput(MouseCode::Wheel), ActionInput(GamepadCode::DPad) })
            CHECK_FALSE(input.Fits(ActionKind::Button));

        for (const ActionInput& input : { zoomKeys, ActionInput(MouseCode::Wheel), ActionInput(GamepadCode::LeftTrigger) })
            CHECK(input.Fits(ActionKind::Axis));
        for (const ActionInput& input : { TestKeys::WASD, ActionInput(KeyCode::E), ActionInput(GamepadCode::LeftStick) })
            CHECK_FALSE(input.Fits(ActionKind::Axis));

        for (const ActionInput& input : { TestKeys::IJKL, ActionInput(GamepadCode::LeftStick), ActionInput(GamepadCode::DPad) })
            CHECK(input.Fits(ActionKind::Axis2D));
        for (const ActionInput& input : { zoomKeys, ActionInput(KeyCode::W), ActionInput(GamepadCode::LeftTrigger) })
            CHECK_FALSE(input.Fits(ActionKind::Axis2D));
    }

    TEST_CASE("One side of a stick is an axis, and one side of the d-pad is a button") {
        for (GamepadCode side : { GamepadCode::LeftStickX, GamepadCode::LeftStickY, GamepadCode::RightStickX, GamepadCode::RightStickY }) {
            CHECK(ActionInput(side).Fits(ActionKind::Axis));
            CHECK_FALSE(ActionInput(side).Fits(ActionKind::Button));
            CHECK_FALSE(ActionInput(side).Fits(ActionKind::Axis2D));
        }

        for (GamepadCode side : { GamepadCode::DPadUp, GamepadCode::DPadDown, GamepadCode::DPadLeft, GamepadCode::DPadRight }) {
            CHECK(ActionInput(side).Fits(ActionKind::Button));
            CHECK_FALSE(ActionInput(side).Fits(ActionKind::Axis));
        }

        CHECK(ActionInput::Axis(GamepadCode::DPadLeft, GamepadCode::DPadRight).Fits(ActionKind::Axis));
        CHECK_FALSE(ActionInput::Axis(GamepadCode::LeftStickX, KeyCode::E).Fits(ActionKind::Axis));
    }

    TEST_CASE("Moving the mouse is only an Axis2D") {
        CHECK(ActionInput(MouseCode::Move).Fits(ActionKind::Axis2D));
        CHECK_FALSE(ActionInput(MouseCode::Move).Fits(ActionKind::Axis));
        CHECK_FALSE(ActionInput(MouseCode::Move).Fits(ActionKind::Button));
        CHECK_FALSE(ActionInput::Axis(KeyCode::Q, MouseCode::Move).Fits(ActionKind::Axis));
    }

    TEST_CASE("Only buttons can be a side of an axis") {
        CHECK(ActionInput::Axis(MouseCode::WheelDown, MouseCode::WheelUp).Fits(ActionKind::Axis));
        CHECK_FALSE(ActionInput::Axis(KeyCode::Q, MouseCode::Wheel).Fits(ActionKind::Axis));
        CHECK_FALSE(ActionInput::Axis2D(KeyCode::W, KeyCode::S, KeyCode::A, GamepadCode::DPad).Fits(ActionKind::Axis2D));
    }
}
