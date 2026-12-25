#include <doctest/doctest.h>

#include <set>

#include <InputTest/ControlSurface.h>

using namespace Thane;

namespace {
    const std::set<InputCode> PartsOfOthers = {
        MouseCode::Wheel, GamepadCode::LeftStickX, GamepadCode::LeftStickY, GamepadCode::RightStickX, GamepadCode::RightStickY,
        GamepadCode::DPadUp, GamepadCode::DPadDown, GamepadCode::DPadLeft, GamepadCode::DPadRight
    };
}

TEST_SUITE("ControlSurface") {
    TEST_CASE("Every input the engine has is on a surface") {
        for (const std::string& name : InputCode::GetAllNames()) {
            InputCode input = InputCode::FromName(name);
            CAPTURE(name);

            bool isShown = ControlSurface::Find(input.Device, GamepadKind::PlayStation).FindControl(input) != nullptr;
            CHECK(isShown != (PartsOfOthers.count(input) > 0));
        }
    }

    TEST_CASE("There is a surface for every kind of gamepad, with the names printed on it") {
        for (const auto& [kind, name] : GamepadKindNames)
            CHECK(ControlSurface::Find(InputCode::DeviceKind::Gamepad, kind).Kind == kind);

        auto getSouth = [](GamepadKind kind) { return ControlSurface::Find(InputCode::DeviceKind::Gamepad, kind).FindControl(GamepadCode::South)->Label; };
        CHECK(getSouth(GamepadKind::Xbox) == "A");
        CHECK(getSouth(GamepadKind::PlayStation) == "Cross");
        CHECK(getSouth(GamepadKind::Switch) == "B");
    }

    TEST_CASE("Only PlayStation has a touchpad to press") {
        CHECK(ControlSurface::Find(InputCode::DeviceKind::Gamepad, GamepadKind::PlayStation).FindControl(GamepadCode::TouchpadPress));
        CHECK_FALSE(ControlSurface::Find(InputCode::DeviceKind::Gamepad, GamepadKind::Xbox).FindControl(GamepadCode::TouchpadPress));
    }

    TEST_CASE("Keys don't lie on top of each other, and all fit on the drawing") {
        const ControlSurface& keyboard = ControlSurface::Find(InputCode::DeviceKind::Keyboard);
        for (const SurfaceControl& a : keyboard.Controls) {
            CHECK(a.X + a.Width <= keyboard.Width);
            CHECK(a.Y + a.Height <= keyboard.Height);

            for (const SurfaceControl& b : keyboard.Controls) {
                bool overlaps = a.X < b.X + b.Width && b.X < a.X + a.Width && a.Y < b.Y + b.Height && b.Y < a.Y + a.Height;
                CHECK((&a == &b || !overlaps));
            }
        }
    }
}
