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

    const HidDevice OnCable = { DualSense, 0xA1, false };
    const HidDevice OnBluetooth = { DualSense, 0xA1, true };

    PlayStationPad HoldSouth() {
        PlayStationPad pad;
        pad.Buttons[0] |= 0x20;
        return pad;
    }

    struct PluggedIn {
        SentInputs Send() {
            SentInputs sent;
            Gamepads.SendInputs(CollectInto(sent));
            return sent;
        }

        SentInputs Send(const PlayStationPad& pad, const void* handle = First) {
            Hear(pad, handle);
            return Send();
        }

        void Hear(const PlayStationPad& pad, const void* handle) {
            if (!Gamepads.IsKnown(handle))
                Gamepads.Add(handle, { DualSense });
            Gamepads.AddReport(handle, pad.DualSenseCable());
        }

        HidGamepads Gamepads = HidGamepads(4);
    };
}

TEST_SUITE("HidGamepads") {
    TEST_CASE("A tap between two frames is heard, and sticks go before buttons") {
        PluggedIn plugged;
        plugged.Send({});

        plugged.Hear(HoldSouth(), First);
        PlayStationPad aim;
        aim.Sticks[2] = 255;
        CHECK(plugged.Send(aim) == SentInputs { { 4, GamepadCode::RightStick, { 1.0f, 0.0f } }, { 4, GamepadCode::South, Pressed }, { 4, GamepadCode::South, Rest } });
    }

    TEST_CASE("A gamepad that is gone lets go, and the next one takes its number") {
        PlayStationPad pad = HoldSouth();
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
        PluggedIn plugged;
        plugged.Send({});
        plugged.Hear(HoldSouth(), First);
        plugged.Gamepads.Remove(First);

        SentInputs tapThenPress = { { 4, GamepadCode::South, Pressed }, { 4, GamepadCode::South, Rest }, { 4, GamepadCode::South, Pressed } };
        CHECK(plugged.Send(HoldSouth(), Second) == tapThenPress);
    }

    TEST_CASE("A new gamepad takes the first free number") {
        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Send({}, Second);
        plugged.Gamepads.Remove(First);
        plugged.Gamepads.Remove(Second);
        CHECK(plugged.Send(HoldSouth(), Third) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("Other devices get no number") {
        PluggedIn plugged;
        plugged.Gamepads.AddReport(First, HoldSouth().DualSenseCable());
        plugged.Gamepads.Add(First, { { 0x046D, 0xC08B } });
        CHECK(plugged.Send(HoldSouth(), First).empty());
        CHECK(plugged.Send(HoldSouth(), Second) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A gamepad on Bluetooth and a cable is one gamepad, and the cable counts") {
        PluggedIn plugged;
        plugged.Gamepads.Add(First, OnBluetooth);
        plugged.Gamepads.Add(Second, OnCable);

        CHECK(plugged.Send(HoldSouth(), First) == SentInputs { { 4, GamepadCode::South, Pressed } });
        CHECK(plugged.Send(HoldSouth(), Second).empty());
        CHECK(plugged.Send({}, First).empty());
        CHECK(plugged.Send({}, Second) == SentInputs { { 4, GamepadCode::South, Rest } });

        plugged.Send(HoldSouth(), Second);
        plugged.Gamepads.Remove(Second);
        CHECK(plugged.Send() == SentInputs { { 4, GamepadCode::South, Rest } });
        CHECK(plugged.Send(HoldSouth(), First) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A gamepad keeps its number and its buttons when only its Bluetooth goes") {
        PluggedIn plugged;
        plugged.Send({}, Third);
        plugged.Gamepads.Add(First, OnBluetooth);
        plugged.Gamepads.Add(Second, OnCable);
        plugged.Send({}, First);
        plugged.Send(HoldSouth(), Second);

        plugged.Gamepads.Remove(Third);
        plugged.Gamepads.Remove(First);
        CHECK(plugged.Send(HoldSouth(), Second).empty());
        CHECK(plugged.Send({}, Second) == SentInputs { { 5, GamepadCode::South, Rest } });
    }

    TEST_CASE("Two gamepads stay two when they have the same address on two cables, or none") {
        for (uint64 address : { 0xA1, 0 }) {
            PluggedIn plugged;
            plugged.Gamepads.Add(First, { DualSense, address, false });
            plugged.Gamepads.Add(Second, { DualSense, address, address == 0 });
            plugged.Send(HoldSouth(), First);
            CHECK(plugged.Send(HoldSouth(), Second) == SentInputs { { 5, GamepadCode::South, Pressed } });
        }
    }
}
