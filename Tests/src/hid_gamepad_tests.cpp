#include <doctest/doctest.h>

#include <Platform/HID/HidGamepads.h>

#include "playstation_pad.h"
#include "sent_inputs.h"

using namespace Thane;

namespace {
    const Vec2f Rest = { 0.0f, 0.0f };
    const Vec2f Pressed = { 1.0f, 0.0f };

    const void* const First = "first";
    const void* const Second = "second";
    const void* const Third = "third";

    struct PluggedIn {
        SentInputs Send() {
            SentInputs sent;
            Gamepads.SendInputs(CollectInto(sent));
            return sent;
        }

        SentInputs Send(const PlayStationPad& pad, const void* device = First) {
            Gamepads.AddReport(device, DualSense, pad.DualSenseCable());
            return Send();
        }

        HidGamepads Gamepads = HidGamepads(4);
    };
}

TEST_SUITE("HidGamepads") {
    TEST_CASE("A tap between two frames is heard, and sticks go before buttons") {
        PluggedIn plugged;
        plugged.Send({});

        PlayStationPad tap;
        tap.Buttons[0] |= 0x20;
        plugged.Gamepads.AddReport(First, DualSense, tap.DualSenseCable());
        PlayStationPad aim;
        aim.Sticks[2] = 255;
        CHECK(plugged.Send(aim) == SentInputs { { 4, GamepadCode::RightStick, { 1.0f, 0.0f } }, { 4, GamepadCode::South, Pressed }, { 4, GamepadCode::South, Rest } });
    }

    TEST_CASE("A gamepad that is gone lets go, and the next one takes its number") {
        PlayStationPad pad;
        pad.Buttons[0] |= 0x20;
        pad.Sticks[0] = 255;

        PluggedIn plugged;
        plugged.Send(pad, First);
        CHECK(plugged.Send(pad, Second) == SentInputs { { 5, GamepadCode::LeftStick, Pressed }, { 5, GamepadCode::South, Pressed } });

        plugged.Gamepads.Remove(First);
        CHECK(plugged.Send() == SentInputs { { 4, GamepadCode::LeftStick, Rest }, { 4, GamepadCode::South, Rest } });
        plugged.Gamepads.Remove(First);
        CHECK(plugged.Send().empty());

        CHECK(plugged.Send(pad, Third) == SentInputs { { 4, GamepadCode::LeftStick, Pressed }, { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A tap is heard when the gamepad is gone and another takes its place in the same frame") {
        PlayStationPad pressed;
        pressed.Buttons[0] |= 0x20;

        PluggedIn plugged;
        plugged.Send({});
        plugged.Gamepads.AddReport(First, DualSense, pressed.DualSenseCable());
        plugged.Gamepads.Remove(First);

        SentInputs tapThenPress = { { 4, GamepadCode::South, Pressed }, { 4, GamepadCode::South, Rest }, { 4, GamepadCode::South, Pressed } };
        CHECK(plugged.Send(pressed, Second) == tapThenPress);
    }

    TEST_CASE("A new gamepad takes the first free number") {
        PlayStationPad pressed;
        pressed.Buttons[0] |= 0x20;

        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Send({}, Second);
        plugged.Gamepads.Remove(First);
        plugged.Gamepads.Remove(Second);
        CHECK(plugged.Send(pressed, Third) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("Other devices get no number") {
        PlayStationPad pad;
        pad.Buttons[0] |= 0x20;

        PluggedIn plugged;
        plugged.Gamepads.AddReport(First, { 0x046D, 0xC08B }, pad.DualSenseCable());
        CHECK(plugged.Send().empty());
    }
}
