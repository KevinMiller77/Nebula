#include <doctest/doctest.h>

#include <algorithm>
#include <map>

#include <Platform/HID/Switch2ProStart.h>

using namespace Thane;

namespace {
    using Bytes = std::vector<uint8>;

    const Bytes StartCommand = { 0x03, 0x91, 0x00, 0x0D, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    const Bytes StartAnswer = { 0x03, 0x01, 0x00, 0x0D, 0x00, 0xF8, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00 };

    const Bytes LeftRange = { 0xF7, 0x27, 0x89, 0x39, 0x06, 0x5F, 0x5E, 0x66, 0x63 };
    const Bytes RightRange = { 0x63, 0x38, 0x83, 0xF0, 0x15, 0x66, 0x6F, 0x56, 0x66 };

    Bytes MakeMemory(size_t start, const Bytes& changes) {
        Bytes memory(64, 0xFF);
        std::copy(changes.begin(), changes.end(), memory.begin() + start);
        return memory;
    }

    struct FakeSwitch {
        Bytes Answer(const Bytes& command) {
            Commands.push_back(command);
            if (command == StartCommand)
                return AnswerToStart;

            REQUIRE(command.size() == 16);
            CHECK(Bytes(command.begin(), command.begin() + 12) == Bytes { 0x02, 0x91, 0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 });

            auto found = Memory.find(command[12] | command[13] << 8 | command[14] << 16 | command[15] << 24);
            if (found == Memory.end())
                return {};

            Bytes answer(16);
            answer.insert(answer.end(), found->second.begin(), found->second.end());
            return answer;
        }

        std::optional<StickRanges> Start() {
            return StartSwitch2Pro([this](const Bytes& command) { return Answer(command); });
        }

        std::map<int, Bytes> Memory = {
            { 0x13080, MakeMemory(40, LeftRange) }, { 0x130C0, MakeMemory(40, RightRange) },
            { 0x1FC040, MakeMemory(0, {}) }, { 0x1FC080, MakeMemory(0, {}) }
        };
        Bytes AnswerToStart = StartAnswer;
        std::vector<Bytes> Commands;
    };
}

TEST_SUITE("Switch2ProStart") {
    TEST_CASE("The stick ranges are read before the gamepad starts to send") {
        FakeSwitch gamepad;
        std::optional<StickRanges> ranges = gamepad.Start();

        REQUIRE(ranges);
        CHECK(ranges->Left.Middle == Vec2f(2039, 2194));
        CHECK(ranges->Right.Middle == Vec2f(2147, 2099));
        CHECK(gamepad.Commands.back() == StartCommand);
        CHECK(std::count(gamepad.Commands.begin(), gamepad.Commands.end(), StartCommand) == 1);
    }

    TEST_CASE("A range that the player measured counts more than the one from the factory, for each stick by itself") {
        Bytes measured = { 0xB2, 0xA1 };
        measured.insert(measured.end(), RightRange.begin(), RightRange.end());

        FakeSwitch left;
        left.Memory[0x1FC040] = MakeMemory(0, measured);
        CHECK(left.Start()->Left.Middle == Vec2f(2147, 2099));

        measured = { 0xB2, 0xA1 };
        measured.insert(measured.end(), LeftRange.begin(), LeftRange.end());

        FakeSwitch right;
        right.Memory[0x1FC080] = MakeMemory(0, measured);
        CHECK(right.Start()->Left.Middle == Vec2f(2039, 2194));
        CHECK(right.Start()->Right.Middle == Vec2f(2039, 2194));
    }

    TEST_CASE("Memory without the whole mark, or cut short, is no range of the player") {
        for (const Bytes& own : { Bytes {}, Bytes { 0xB2 }, MakeMemory(0, { 0xB2 }), MakeMemory(1, { 0xA1 }) }) {
            FakeSwitch gamepad;
            gamepad.Memory[0x1FC040] = own;
            CHECK(gamepad.Start()->Left.Middle == Vec2f(2039, 2194));
        }
    }

    TEST_CASE("A gamepad whose memory can't be read still starts, with the usual ranges") {
        FakeSwitch gamepad;
        gamepad.Memory.clear();

        std::optional<StickRanges> ranges = gamepad.Start();
        REQUIRE(ranges);
        CHECK(ranges->Left.Middle == StickRange().Middle);
        CHECK(ranges->Right.Middle == StickRange().Middle);
    }

    TEST_CASE("Without the right answer, the gamepad hasn't started") {
        for (const Bytes& answer : { Bytes {}, Bytes { 0x03 }, Bytes { 0x02, 0x01 }, Bytes { 0x03, 0x00 } }) {
            FakeSwitch gamepad;
            gamepad.AnswerToStart = answer;
            CHECK_FALSE(gamepad.Start());
        }
    }
}
