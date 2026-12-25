#include <doctest/doctest.h>

#include <set>

#include <Platform/HID/HidGamepads.h>

#include "playstation_pad.h"
#include "sent_inputs.h"
#include "switch_pad.h"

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
            Gamepads.SendInputs(CollectInto(sent, Lost, Found));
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
        std::vector<int> Lost;
        FoundGamepads Found;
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
        CHECK(plugged.Send() == SentInputs { { 4, GamepadCode::South, Rest }, { 4, GamepadCode::LeftStick, Rest } });
        plugged.Gamepads.Remove(First);
        CHECK(plugged.Send().empty());
        CHECK(plugged.Lost == std::vector<int> { 4 });

        CHECK(plugged.Send(pad, Third) == SentInputs { { 4, GamepadCode::LeftStick, Pressed }, { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A tap is heard when the gamepad is gone, and one that comes in the same frame gets another number") {
        PluggedIn plugged;
        plugged.Send({});
        plugged.Hear(HoldSouth(), First);
        plugged.Gamepads.Remove(First);

        SentInputs tapThenPress = { { 4, GamepadCode::South, Pressed }, { 4, GamepadCode::South, Rest }, { 5, GamepadCode::South, Pressed } };
        CHECK(plugged.Send(HoldSouth(), Second) == tapThenPress);
        CHECK(plugged.Lost == std::vector<int> { 4 });
    }

    TEST_CASE("A new gamepad takes the first free number") {
        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Send({}, Second);
        plugged.Gamepads.Remove(First);
        plugged.Gamepads.Remove(Second);
        plugged.Send();
        CHECK(plugged.Send(HoldSouth(), Third) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A lost gamepad is found again when it is back, but not before it sends") {
        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Gamepads.Remove(First);
        plugged.Send();
        plugged.Gamepads.Add(First, { Switch2Pro });
        plugged.Send();
        CHECK(plugged.Found == FoundGamepads { { 4, GamepadKind::PlayStation } });

        plugged.Send({}, Second);
        CHECK(plugged.Found == FoundGamepads { { 4, GamepadKind::PlayStation }, { 4, GamepadKind::PlayStation } });
    }

    TEST_CASE("Other devices get no number") {
        PluggedIn plugged;
        plugged.Gamepads.AddReport(First, HoldSouth().DualSenseCable());
        plugged.Gamepads.Add(First, { { 0x046D, 0xC08B } });
        CHECK(plugged.Send(HoldSouth(), First).empty());
        CHECK(plugged.Send(HoldSouth(), Second) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A Switch 2 Pro is read with its own stick ranges, beside a PlayStation gamepad") {
        HidDevice switchPro = { Switch2Pro };
        switchPro.Ranges.Left = { { 2000, 2000 }, { 500, 500 }, { 1000, 1000 } };
        switchPro.Ranges.Right = { { 2200, 2200 }, { 500, 500 }, { 1000, 1000 } };

        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Gamepads.Add(Second, switchPro);
        plugged.Gamepads.AddReport(Second, HoldSwitchSouth(PackPlace(1500, 2000), PackPlace(2450, 2200)));

        CHECK(plugged.Send() == SentInputs { { 5, GamepadCode::LeftStick, { -0.5f, 0.0f } }, { 5, GamepadCode::RightStick, { 0.5f, 0.0f } }, { 5, GamepadCode::South, Pressed } });

        Bytes atRest = { 0x30 };
        atRest.resize(49);
        plugged.Gamepads.Add(Third, { SwitchPro });
        plugged.Gamepads.AddReport(Third, atRest);
        plugged.Send();
        CHECK(plugged.Found == FoundGamepads { { 4, GamepadKind::PlayStation }, { 5, GamepadKind::Switch }, { 6, GamepadKind::Switch } });
    }

    TEST_CASE("A gamepad that is added again keeps its number and what it holds") {
        PluggedIn plugged;
        plugged.Send({}, First);
        plugged.Send(HoldSouth(), Second);

        plugged.Gamepads.Remove(First);
        plugged.Gamepads.Add(Second, { DualSense });
        CHECK(plugged.Send(HoldSouth(), Second).empty());
        CHECK(plugged.Send({}, Second) == SentInputs { { 5, GamepadCode::South, Rest } });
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
        CHECK(plugged.Lost.empty());

        plugged.Gamepads.Remove(First);
        plugged.Send();
        CHECK(plugged.Lost == std::vector<int> { 4 });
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
        CHECK(plugged.Lost == std::vector<int> { 4 });
        CHECK(plugged.Send({}, Second) == SentInputs { { 5, GamepadCode::South, Rest } });
    }

    TEST_CASE("Only quiet Bluetooth gamepads are asked about, and the ones that are off let go") {
        const char handles[7] = {};
        PluggedIn plugged;
        for (uint64 i = 0; i < 7; i++) {
            bool isCable = i == 5;
            plugged.Gamepads.Add(&handles[i], { DualSense, i == 6 ? 0 : 0xA0 + i, !isCable });
            plugged.Send(HoldSouth(), &handles[i]);
        }
        plugged.Gamepads.Remove(&handles[0]);
        plugged.Send();

        std::set<uint64> asked;
        auto isConnected = [&](uint64 address) {
            CHECK(asked.insert(address).second);
            return address == 0xA2;
        };

        plugged.Gamepads.LetGoOfSwitchedOff(9.0f, isConnected);
        plugged.Gamepads.LetGoOfSwitchedOff(0.45f, isConnected);
        CHECK(asked.empty());

        plugged.Hear(HoldSouth(), &handles[1]);
        plugged.Gamepads.LetGoOfSwitchedOff(0.1f, isConnected);
        CHECK(asked == std::set<uint64> { 0xA2, 0xA3, 0xA4 });
        CHECK(plugged.Send() == SentInputs { { 7, GamepadCode::South, Rest }, { 8, GamepadCode::South, Rest } });

        asked.clear();
        plugged.Hear(HoldSouth(), &handles[1]);
        plugged.Gamepads.LetGoOfSwitchedOff(0.1f, isConnected);
        plugged.Gamepads.LetGoOfSwitchedOff(0.45f, isConnected);
        CHECK(asked == std::set<uint64> { 0xA2 });
    }

    TEST_CASE("A gamepad that is switched off frees its number, and takes one again when it is back") {
        auto isConnected = [](uint64) { return false; };

        PluggedIn plugged;
        plugged.Gamepads.Add(First, OnBluetooth);
        plugged.Send(HoldSouth(), First);
        plugged.Gamepads.LetGoOfSwitchedOff(0.0f, isConnected);
        plugged.Gamepads.LetGoOfSwitchedOff(1.0f, isConnected);

        CHECK(plugged.Send({}, Second) == SentInputs { { 4, GamepadCode::South, Rest } });
        CHECK(plugged.Lost == std::vector<int> { 4 });
        CHECK(plugged.Send(HoldSouth(), First) == SentInputs { { 4, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A gamepad on a cable keeps its buttons when its Bluetooth is quiet") {
        PluggedIn plugged;
        plugged.Gamepads.Add(First, OnBluetooth);
        plugged.Gamepads.Add(Second, OnCable);
        plugged.Send({}, First);
        plugged.Send(HoldSouth(), Second);

        for (int i = 0; i < 3; i++)
            plugged.Gamepads.LetGoOfSwitchedOff(1.0f, [](uint64) { return false; });
        CHECK(plugged.Send().empty());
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
