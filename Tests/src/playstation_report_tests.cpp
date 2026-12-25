#include <doctest/doctest.h>

#include <tuple>

#include "playstation_pad.h"

using namespace Thane;

namespace {
    const Vec2f Rest = { 0.0f, 0.0f };
    const Vec2f Pressed = { 1.0f, 0.0f };
}

TEST_SUITE("PlayStationReport") {
    TEST_CASE("Every PlayStation report has the same inputs, each in its place") {
        PlayStationPad pad;
        pad.Sticks[0] = 255;
        pad.Sticks[1] = 0;
        pad.Sticks[2] = 0;
        pad.Sticks[3] = 192;
        pad.Triggers[0] = 255;
        pad.Triggers[1] = 51;
        pad.Buttons[0] = 0x20 | 3;
        pad.Buttons[1] = 0x01 | 0x20;
        pad.Buttons[2] = 0x02;

        const std::pair<HidProduct, Bytes> reports[] = {
            { DualSense, pad.DualSenseCable() }, { DualSense, pad.DualSenseBluetooth() }, { DualSense, pad.DualSenseSimpleBluetooth() }, { DualSense, pad.DualSenseSimpleBluetooth(10) },
            { DualShock, pad.DualShockCable() }, { DualShock, pad.InDualShockPlaces(10) }, { DualShock, pad.DualShockBluetooth() }
        };
        for (const auto& [product, bytes] : reports) {
            std::optional<GamepadReport> report = ReadPlayStationReport(product, bytes);
            REQUIRE(report);
            CHECK(report->Sticks[GamepadCode::LeftStick] == Vec2f(1.0f, 1.0f));
            CHECK(report->Sticks[GamepadCode::RightStick] == Vec2f(-1.0f, -64 / 127.0f));
            CHECK(report->Buttons[GamepadCode::LeftTrigger] == Pressed);
            CHECK(report->Buttons[GamepadCode::RightTrigger] == Vec2f(0.2f, 0.0f));
            CHECK(report->Buttons[GamepadCode::DPad] == Vec2f(1.0f, -1.0f));

            for (const auto& [input, amount] : report->Buttons) {
                bool isPressed = input == GamepadCode::South || input == GamepadCode::LeftShoulder || input == GamepadCode::Start || input == GamepadCode::TouchpadPress;
                if (input != GamepadCode::DPad && input != GamepadCode::LeftTrigger && input != GamepadCode::RightTrigger)
                    CHECK(amount == (isPressed ? Pressed : Rest));
            }
        }
    }

    TEST_CASE("Every button of a PlayStation gamepad has its place") {
        const std::tuple<int, uint8, GamepadCode> buttons[] = {
            { 0, 0x10, GamepadCode::West }, { 0, 0x20, GamepadCode::South }, { 0, 0x40, GamepadCode::East }, { 0, 0x80, GamepadCode::North },
            { 1, 0x01, GamepadCode::LeftShoulder }, { 1, 0x02, GamepadCode::RightShoulder }, { 1, 0x10, GamepadCode::Select }, { 1, 0x20, GamepadCode::Start },
            { 1, 0x40, GamepadCode::LeftStickPress }, { 1, 0x80, GamepadCode::RightStickPress }, { 2, 0x02, GamepadCode::TouchpadPress }
        };

        for (const auto& [byte, bit, input] : buttons) {
            PlayStationPad pad;
            pad.Buttons[byte] |= bit;

            GamepadTracker::Amounts expected = ReadPlayStationReport(DualSense, PlayStationPad().DualSenseCable())->Buttons;
            CHECK(expected[input] == Rest);
            expected[input] = Pressed;
            CHECK(ReadPlayStationReport(DualSense, pad.DualSenseCable())->Buttons == expected);
        }
    }

    TEST_CASE("The d-pad goes clockwise from up") {
        const Vec2f directions[] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 }, { 0, 0 }, { 0, 0 } };
        for (size_t i = 0; i < std::size(directions); i++) {
            PlayStationPad pad;
            pad.Buttons[0] = (uint8)i;
            CHECK(ReadPlayStationReport(DualSense, pad.DualSenseCable())->Buttons[GamepadCode::DPad] == directions[i]);
        }
    }

    TEST_CASE("Other devices and broken reports are ignored") {
        PlayStationPad pad;
        pad.Buttons[0] |= 0x20;

        CHECK_FALSE(ReadPlayStationReport({ 0x045E, 0x0CE6 }, pad.DualSenseCable()));
        CHECK_FALSE(ReadPlayStationReport({ 0x054C, 0x0268 }, pad.DualSenseCable()));
        CHECK_FALSE(ReadPlayStationReport(DualSense, {}));
        CHECK_FALSE(ReadPlayStationReport(DualSense, { 0x01, 128, 128 }));
        CHECK_FALSE(ReadPlayStationReport(DualSense, pad.DualShockBluetooth()));
        CHECK_FALSE(ReadPlayStationReport(DualShock, pad.DualSenseBluetooth()));
        CHECK_FALSE(ReadPlayStationReport(DualSense, pad.DualSenseSimpleBluetooth(63)));
    }

    TEST_CASE("A report that is one byte too short is ignored") {
        PlayStationPad pad;
        const std::tuple<HidProduct, Bytes, size_t> reports[] = {
            { DualShock, pad.DualShockCable(), 10 }, { DualShock, pad.DualShockBluetooth(), 12 }, { DualSense, pad.DualSenseBluetooth(), 12 }
        };

        for (auto [product, bytes, shortest] : reports) {
            bytes.resize(shortest);
            CHECK(ReadPlayStationReport(product, bytes));
            bytes.pop_back();
            CHECK_FALSE(ReadPlayStationReport(product, bytes));
        }
    }

    TEST_CASE("A gamepad gives its own address, last byte first") {
        for (int dualSense : { 0x0CE6, 0x0DF2 })
            CHECK(FindAddressReport({ 0x054C, dualSense }) == 0x09);
        for (int dualShock : { 0x05C4, 0x09CC })
            CHECK(FindAddressReport({ 0x054C, dualShock }) == 0x12);
        for (HidProduct other : { HidProduct { 0x045E, 0x0CE6 }, HidProduct { 0x054C, 0x0268 }, HidProduct { 0x054C, 0x0BA0 } })
            CHECK_FALSE(FindAddressReport(other));

        CHECK(ReadGamepadAddress({ 0x09, 0x66, 0x55, 0x44, 0x33, 0x22, 0x1A, 0x08 }) == 0x1A2233445566);
        CHECK(ReadGamepadAddress({ 0x09, 0x66, 0x55, 0x44, 0x33, 0x22 }) == 0);
    }

    TEST_CASE("A serial number counts as an address only if all of it is one") {
        CHECK(ParseGamepadAddress(L"1a2233445566") == 0x1A2233445566);
        for (const wchar_t* serial : { L"", L"1a", L"1a:22:33:44:55:66", L"1a22334455zz", L"1a223344556677" })
            CHECK(ParseGamepadAddress(serial) == 0);
    }

    TEST_CASE("Every PlayStation 4 and 5 gamepad is known") {
        PlayStationPad pad;
        for (int dualSense : { 0x0CE6, 0x0DF2 })
            CHECK(ReadPlayStationReport({ 0x054C, dualSense }, pad.DualSenseBluetooth()));
        for (int dualShock : { 0x05C4, 0x09CC, 0x0BA0 })
            CHECK(ReadPlayStationReport({ 0x054C, dualShock }, pad.DualShockBluetooth()));
    }

    TEST_CASE("Sony's USB adapter holds nothing while no gamepad is connected to it") {
        Bytes empty(64, 0);
        empty[0] = 0x01;
        empty[31] = 0x04;

        std::optional<GamepadReport> report = ReadPlayStationReport({ 0x054C, 0x0BA0 }, empty);
        REQUIRE(report);
        for (const GamepadTracker::Amounts& amounts : { report->Sticks, report->Buttons }) {
            for (const auto& [input, amount] : amounts)
                CHECK(amount == Rest);
        }
    }
}
