#include <doctest/doctest.h>

#include <algorithm>
#include <deque>
#include <map>

#include <Platform/HID/SwitchProStart.h>

#include "switch_pad.h"

using namespace Thane;

namespace {
    Bytes Join(std::initializer_list<Bytes> parts) {
        Bytes all;
        for (const Bytes& part : parts)
            all.insert(all.end(), part.begin(), part.end());
        return all;
    }

    struct FakeSwitchPro {
        FakeSwitchPro() {
            Memory[0x603D] = Join({ PackPlace(1500, 1400), PackPlace(2000, 1900), PackPlace(1300, 1200) });
            Memory[0x6046] = Join({ PackPlace(2100, 2200), PackPlace(1310, 1210), PackPlace(1510, 1410) });
            Memory[0x8010] = Bytes(11, 0xFF);
            Memory[0x801B] = Bytes(11, 0xFF);
        }

        bool Hear(const Bytes& report) {
            Reports.push_back({ 0x30, 0x00, 0x8E });
            if (report[0] == 0x80) {
                CableCommands.push_back(report[1]);
                if (report[1] != 0x04 && IsAnswering)
                    Reports.push_back({ 0x81, report[1] });
                return true;
            }

            REQUIRE(report.size() > 11);
            CHECK(report[0] == 0x01);
            CHECK(Bytes(report.begin() + 2, report.begin() + 10) == Bytes { 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40 });

            Bytes answer(13);
            answer[0] = 0x21;
            answer.push_back(IsRefusing ? 0x00 : 0x90);
            answer.push_back(report[10]);
            if (report[10] == 0x10) {
                Bytes place(report.begin() + 11, report.end());
                Bytes stored = Memory[place[0] | place[1] << 8 | place[2] << 16 | place[3] << 24];
                CHECK(place[4] >= stored.size());
                answer = Join({ answer, place, stored });
            } else {
                IsSendingAll = report[10] == 0x03 && report[11] == 0x30 && !IsRefusing;
            }

            if (IsRepeatingAnswers)
                Reports.push_back(LastAnswer);
            if (IsAnswering)
                Reports.push_back(answer);

            LastAnswer = answer;
            return true;
        }

        std::optional<StickRanges> Start(bool isBluetooth = false) {
            return StartSwitchPro({ [this](const Bytes& report) { return Hear(report); }, [this] { return TakeReport(); } }, isBluetooth);
        }

        Bytes TakeReport() {
            Waits++;
            if (Reports.empty())
                return {};

            Bytes report = Reports.front();
            Reports.pop_front();
            return report;
        }

        std::map<int, Bytes> Memory;
        std::deque<Bytes> Reports;
        Bytes CableCommands;
        Bytes LastAnswer = { 0x21 };
        int Waits = 0;

        bool IsAnswering = true;
        bool IsRepeatingAnswers = false;
        bool IsRefusing = false;
        bool IsSendingAll = false;
    };
}

TEST_SUITE("SwitchProStart") {
    TEST_CASE("On a cable it is greeted first, then it sends everything") {
        FakeSwitchPro gamepad;
        CHECK(gamepad.Start());
        CHECK(gamepad.CableCommands == Bytes { 0x02, 0x03, 0x02, 0x04 });
        CHECK(gamepad.IsSendingAll);
    }

    TEST_CASE("Over Bluetooth it needs no greeting") {
        FakeSwitchPro gamepad;
        CHECK(gamepad.Start(true));
        CHECK(gamepad.CableCommands.empty());
        CHECK(gamepad.IsSendingAll);
    }

    TEST_CASE("Each stick's range is read in its own order") {
        std::optional<StickRanges> ranges = FakeSwitchPro().Start();
        REQUIRE(ranges);

        CHECK(ranges->Left.Middle == Vec2f(2000, 1900));
        CHECK(ranges->Left.ReachAbove == Vec2f(1500, 1400));
        CHECK(ranges->Left.ReachBelow == Vec2f(1300, 1200));
        CHECK(ranges->Right.Middle == Vec2f(2100, 2200));
        CHECK(ranges->Right.ReachAbove == Vec2f(1510, 1410));
        CHECK(ranges->Right.ReachBelow == Vec2f(1310, 1210));
    }

    TEST_CASE("A range that the player measured counts more than the one from the factory") {
        FakeSwitchPro gamepad;
        gamepad.Memory[0x801B] = Join({ { 0xB2, 0xA1 }, PackPlace(2222, 2111), PackPlace(1000, 1000), PackPlace(1000, 1000) });

        std::optional<StickRanges> ranges = gamepad.Start();
        REQUIRE(ranges);
        CHECK(ranges->Left.Middle == Vec2f(2000, 1900));
        CHECK(ranges->Right.Middle == Vec2f(2222, 2111));
    }

    TEST_CASE("A gamepad that is silent or refuses hasn't started") {
        for (bool isBluetooth : { false, true }) {
            FakeSwitchPro silent;
            silent.IsAnswering = false;
            CHECK_FALSE(silent.Start(isBluetooth));
            CHECK(silent.Waits <= 10);

            FakeSwitchPro refusing;
            refusing.IsRefusing = true;
            CHECK_FALSE(refusing.Start(isBluetooth));
        }
    }

    TEST_CASE("A late answer about one stick isn't taken for the other one") {
        FakeSwitchPro gamepad;
        gamepad.IsRepeatingAnswers = true;

        std::optional<StickRanges> ranges = gamepad.Start();
        REQUIRE(ranges);
        CHECK(ranges->Left.Middle == Vec2f(2000, 1900));
        CHECK(ranges->Right.Middle == Vec2f(2100, 2200));
    }

    TEST_CASE("Memory that is cut short gives the usual range") {
        FakeSwitchPro gamepad;
        gamepad.Memory[0x603D].pop_back();

        std::optional<StickRanges> ranges = gamepad.Start();
        REQUIRE(ranges);
        CHECK(ranges->Left.Middle == StickRange().Middle);
        CHECK(ranges->Right.Middle == Vec2f(2100, 2200));
    }
}
