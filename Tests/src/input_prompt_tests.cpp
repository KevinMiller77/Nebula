#include <doctest/doctest.h>

#include <Asset/AssetTypes.h>
#include <Prompts/InputPrompts.h>

using namespace Thane;

TEST_SUITE("InputPrompts") {
    TEST_CASE("The text of an input is what a player calls it") {
        CHECK(InputPrompts::GetText(KeyCode::E) == "E");
        CHECK(InputPrompts::GetText(KeyCode::D1) == "1");
        CHECK(InputPrompts::GetText(KeyCode::D) == "D");
        CHECK(InputPrompts::GetText(KeyCode::F13) == "F13");
        CHECK(InputPrompts::GetText(KeyCode::KP7) == "Num 7");
        CHECK(InputPrompts::GetText(KeyCode::KPSubtract) == "Num -");
        CHECK(InputPrompts::GetText(KeyCode::KPEnter) == "Num Enter");
        CHECK(InputPrompts::GetText(KeyCode::LeftShift) == "Left Shift");

        CHECK(InputPrompts::GetText(MouseCode::ButtonLeft) == "Mouse Left");
        CHECK(InputPrompts::GetText(MouseCode::WheelUp) == "Mouse Wheel Up");
        CHECK(InputPrompts::GetText(GamepadCode::DPadUp) == "DPad Up");

        CHECK(InputPrompts::GetText(InputCode::FromName("Key.Spcae")) == "Key.Spcae");
    }

    TEST_CASE("The kind of gamepad decides the pictures and the texts") {
        AssetTypes::RegisterEngineTypes();
        Ref<PromptSet> keyboard = InputPrompts::GetPromptSet(InputCode::DeviceKind::Keyboard);
        Ref<PromptSet> xbox = InputPrompts::GetPromptSet(InputCode::DeviceKind::Gamepad);
        REQUIRE(keyboard);
        REQUIRE(xbox);
        CHECK(InputPrompts::GetPromptSet(InputCode::DeviceKind::Mouse) == keyboard);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "A");
        CHECK(InputPrompts::GetText(GamepadCode::LeftStickPress) == "LS");

        InputPrompts::SetGamepadKind(GamepadKind::Switch);
        CHECK(InputPrompts::GetPromptSet(InputCode::DeviceKind::Gamepad) != xbox);
        CHECK(InputPrompts::GetPromptSet(InputCode::DeviceKind::Keyboard) == keyboard);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "B");

        InputPrompts::SetGamepadKind(GamepadKind::PlayStation);
        CHECK(InputPrompts::GetText(GamepadCode::South) == "Cross");
        InputPrompts::SetGamepadKind(GamepadKind::Xbox);
    }
}
