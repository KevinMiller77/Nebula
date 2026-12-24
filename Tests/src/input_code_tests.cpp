#include <doctest/doctest.h>

#include <set>
#include <vector>

#include <Events/InputCodes.h>

using namespace Thane;

TEST_SUITE("InputCode") {
    TEST_CASE("Every input has a name, and the name leads back to it") {
        std::vector<InputCode> inputs = { KeyCode::Space, KeyCode::W, MouseCode::ButtonLeft, MouseCode::WheelUp, MouseCode::Move };
        for (int code = (int)GamepadCode::South; code <= (int)GamepadCode::DPadRight; code++)
            inputs.push_back((GamepadCode)code);

        for (const InputCode& input : inputs)
            CHECK(InputCode::FromName(input.GetName()) == input);

        CHECK(InputCode(KeyCode::Space).GetName() == "Key.Space");
        CHECK(InputCode(MouseCode::ButtonLeft).GetName() == "Mouse.Left");
        CHECK(InputCode(MouseCode::Wheel).GetName() == "Mouse.Wheel");
        CHECK(InputCode(GamepadCode::South).GetName() == "Pad.South");
    }

    TEST_CASE("Inputs with the same number on different devices are different") {
        CHECK_FALSE(InputCode(MouseCode::ButtonLeft) == InputCode(GamepadCode::South));
        CHECK(std::set<InputCode> { MouseCode::ButtonLeft, GamepadCode::South, MouseCode::ButtonLeft }.size() == 2);
    }

    TEST_CASE("An unknown input keeps its name") {
        InputCode unknown = InputCode::FromName("Key.Spcae");
        CHECK_FALSE(unknown.IsKnown());
        CHECK(unknown.GetName() == "Key.Spcae");
        CHECK(InputCode::FindSimilarName("Key.Spcae") == "Key.Space");
    }
}
