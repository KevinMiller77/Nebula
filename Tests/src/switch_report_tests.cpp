#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

#include <Platform/HID/SwitchReport.h>

using namespace Thane;

namespace {
    const HidProduct SwitchPro = { 0x057E, 0x2009 };
    const HidProduct Switch2Pro = { 0x057E, 0x2069 };

    using Bytes = std::vector<uint8>;

    const Bytes AtRest = { 0x09, 0x00, 0x0F, 0x00, 0x00, 0x00, 0xFB, 0x47, 0x8B, 0x7D, 0x88, 0x84, 0x30 };
    const Bytes LeftStickRange = { 0xF7, 0x27, 0x89, 0x39, 0x06, 0x5F, 0x5E, 0x66, 0x63 };
    const Bytes RightStickRange = { 0x63, 0x38, 0x83, 0xF0, 0x15, 0x66, 0x6F, 0x56, 0x66 };

    const size_t LeftStickStart = 6;
    const size_t RightStickStart = 9;

    const StickRange UnevenRange = { { 2000, 1800 }, { 1000, 800 }, { 500, 400 } };

    Bytes MakeReport(size_t start = 0, const Bytes& changes = {}) {
        Bytes bytes = AtRest;
        bytes.resize(64);
        std::copy(changes.begin(), changes.end(), bytes.begin() + start);
        return bytes;
    }

    Bytes PackPlace(int x, int y) {
        return { (uint8)x, (uint8)(x >> 8 | (y & 0x0F) << 4), (uint8)(y >> 4) };
    }

    const StickRanges KnownRanges = { ReadStickRange(LeftStickRange, 0), ReadStickRange(RightStickRange, 0) };

    GamepadReport Read(const Bytes& bytes, const StickRanges& ranges = KnownRanges) {
        std::optional<GamepadReport> report = ReadSwitchReport(Switch2Pro, bytes, ranges);
        REQUIRE(report);
        return *report;
    }

    struct Press {
        size_t Byte;
        uint8 Bit;
        GamepadCode Input;
        Vec2f Amount;
    };

    void CheckPresses(const HidProduct& product, Bytes atRest, const std::vector<Press>& presses) {
        GamepadTracker::Amounts nothing;
        for (const Press& press : presses)
            nothing[press.Input] = { 0, 0 };

        CHECK(ReadSwitchReport(product, atRest, {})->Buttons == nothing);
        for (const Press& press : presses) {
            CAPTURE(press.Byte);
            CAPTURE((int)press.Bit);

            Bytes bytes = atRest;
            bytes[press.Byte] = press.Bit;

            GamepadTracker::Amounts expected = nothing;
            expected[press.Input] = press.Amount;
            CHECK(ReadSwitchReport(product, bytes, {})->Buttons == expected);
        }
    }

    bool IsUsualRange(const StickRange& range) {
        StickRange usual;
        return range.Middle == usual.Middle && range.ReachAbove == usual.ReachAbove && range.ReachBelow == usual.ReachBelow;
    }
}

TEST_SUITE("SwitchReport") {
    TEST_CASE("Every button of a Switch 2 Pro has its place") {
        CheckPresses(Switch2Pro, MakeReport(), {
            { 3, 0x01, GamepadCode::South, { 1, 0 } }, { 3, 0x02, GamepadCode::East, { 1, 0 } },
            { 3, 0x04, GamepadCode::West, { 1, 0 } }, { 3, 0x08, GamepadCode::North, { 1, 0 } },
            { 3, 0x10, GamepadCode::RightShoulder, { 1, 0 } }, { 3, 0x20, GamepadCode::RightTrigger, { 1, 0 } },
            { 3, 0x40, GamepadCode::Start, { 1, 0 } }, { 3, 0x80, GamepadCode::RightStickPress, { 1, 0 } },
            { 4, 0x01, GamepadCode::DPad, { 0, -1 } }, { 4, 0x02, GamepadCode::DPad, { 1, 0 } },
            { 4, 0x04, GamepadCode::DPad, { -1, 0 } }, { 4, 0x08, GamepadCode::DPad, { 0, 1 } },
            { 4, 0x10, GamepadCode::LeftShoulder, { 1, 0 } }, { 4, 0x20, GamepadCode::LeftTrigger, { 1, 0 } },
            { 4, 0x40, GamepadCode::Select, { 1, 0 } }, { 4, 0x80, GamepadCode::LeftStickPress, { 1, 0 } }
        });
    }

    TEST_CASE("Every button of a Switch Pro has its place") {
        Bytes atRest = { 0x30, 0x00, 0x8E };
        atRest.resize(49);

        CheckPresses(SwitchPro, atRest, {
            { 3, 0x01, GamepadCode::West, { 1, 0 } }, { 3, 0x02, GamepadCode::North, { 1, 0 } },
            { 3, 0x04, GamepadCode::South, { 1, 0 } }, { 3, 0x08, GamepadCode::East, { 1, 0 } },
            { 3, 0x40, GamepadCode::RightShoulder, { 1, 0 } }, { 3, 0x80, GamepadCode::RightTrigger, { 1, 0 } },
            { 4, 0x01, GamepadCode::Select, { 1, 0 } }, { 4, 0x02, GamepadCode::Start, { 1, 0 } },
            { 4, 0x04, GamepadCode::RightStickPress, { 1, 0 } }, { 4, 0x08, GamepadCode::LeftStickPress, { 1, 0 } },
            { 5, 0x01, GamepadCode::DPad, { 0, -1 } }, { 5, 0x02, GamepadCode::DPad, { 0, 1 } },
            { 5, 0x04, GamepadCode::DPad, { 1, 0 } }, { 5, 0x08, GamepadCode::DPad, { -1, 0 } },
            { 5, 0x40, GamepadCode::LeftShoulder, { 1, 0 } }, { 5, 0x80, GamepadCode::LeftTrigger, { 1, 0 } }
        });
    }

    TEST_CASE("Two D-pad directions at once are a diagonal") {
        CHECK(Read(MakeReport(4, { 0x0A })).Buttons[GamepadCode::DPad] == Vec2f(1, 1));
    }

    TEST_CASE("Sticks rest in the middle that the gamepad remembers") {
        GamepadReport report = Read(MakeReport());
        for (GamepadCode stick : { GamepadCode::LeftStick, GamepadCode::RightStick }) {
            CHECK(std::abs(report.Sticks[stick].X) < 0.05f);
            CHECK(std::abs(report.Sticks[stick].Y) < 0.05f);
        }
    }

    TEST_CASE("Each stick is read by itself, and each direction has its own reach") {
        struct Push {
            Bytes Place;
            Vec2f Amount;
        };

        const Push pushes[] = {
            { PackPlace(2000, 1800), { 0, 0 } },
            { PackPlace(2500, 1800), { 0.5f, 0 } }, { PackPlace(1750, 1800), { -0.5f, 0 } },
            { PackPlace(2000, 2200), { 0, 0.5f } }, { PackPlace(2000, 1600), { 0, -0.5f } },
            { PackPlace(4095, 4095), { 1, 1 } }, { PackPlace(0, 0), { -1, -1 } }
        };

        for (const Push& push : pushes) {
            GamepadReport left = Read(MakeReport(LeftStickStart, push.Place), { UnevenRange, {} });
            CHECK(left.Sticks[GamepadCode::LeftStick] == push.Amount);
            CHECK(std::abs(left.Sticks[GamepadCode::RightStick].X) < 0.1f);

            GamepadReport right = Read(MakeReport(RightStickStart, push.Place), { {}, UnevenRange });
            CHECK(right.Sticks[GamepadCode::RightStick] == push.Amount);
            CHECK(std::abs(right.Sticks[GamepadCode::LeftStick].X) < 0.1f);
        }
    }

    TEST_CASE("The stick range is read from the gamepad's memory") {
        CHECK(KnownRanges.Left.Middle == Vec2f(2039, 2194));
        CHECK(KnownRanges.Left.ReachAbove == Vec2f(1593, 1520));
        CHECK(KnownRanges.Left.ReachBelow == Vec2f(1630, 1590));
    }

    TEST_CASE("A range that can't be right gives the usual one") {
        CHECK(IsUsualRange(ReadStickRange({}, 0)));
        CHECK(IsUsualRange(ReadStickRange(LeftStickRange, 1)));

        for (size_t pair = 0; pair < 9; pair += 3) {
            CAPTURE(pair);

            for (const Bytes& broken : { PackPlace(0, 1500), PackPlace(1500, 0), PackPlace(4095, 1500), PackPlace(1500, 4095) }) {
                Bytes range = LeftStickRange;
                std::copy(broken.begin(), broken.end(), range.begin() + pair);
                CHECK(IsUsualRange(ReadStickRange(range, 0)));
            }
        }
    }

    TEST_CASE("Other gamepads and other reports are left alone") {
        Bytes tooShort = MakeReport();
        tooShort.pop_back();

        CHECK_FALSE(ReadSwitchReport({ 0x054C, 0x0CE6 }, MakeReport(), {}));
        CHECK_FALSE(ReadSwitchReport(SwitchPro, MakeReport(), {}));
        CHECK_FALSE(ReadSwitchReport({ 0x057E, 0x2006 }, MakeReport(), {}));
        CHECK_FALSE(ReadSwitchReport({ 0x054C, 0x2069 }, MakeReport(), {}));
        CHECK_FALSE(ReadSwitchReport(Switch2Pro, MakeReport(0, { 0x05 }), {}));
        CHECK_FALSE(ReadSwitchReport(Switch2Pro, tooShort, {}));
        CHECK_FALSE(ReadSwitchReport(Switch2Pro, {}, {}));
    }
}
