#include "Switch2ProStart.h"

namespace Thane {
    static const std::vector<uint8> s_StartCommand = { 0x03, 0x91, 0x00, 0x0D, 0x00, 0x08, 0x00, 0x00, 0x01, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    static const std::vector<uint8> s_ReadCommand = { 0x02, 0x91, 0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    static constexpr uint8 s_IsAnswer = 0x01;

    static constexpr size_t s_MemoryStart = 16;
    static constexpr size_t s_FactoryRangeStart = s_MemoryStart + 40;
    static constexpr size_t s_OwnRangeStart = s_MemoryStart + 2;
    static constexpr uint8 s_OwnRangeMark[] = { 0xB2, 0xA1 };

    namespace {
        struct StickMemory {
            uint32 FactoryRange;
            uint32 OwnRange;
        };
    }

    static constexpr StickMemory s_LeftStick = { 0x13080, 0x1FC040 };
    static constexpr StickMemory s_RightStick = { 0x130C0, 0x1FC080 };

    static std::vector<uint8> AskForMemory(const AskSwitchFn& ask, uint32 address) {
        std::vector<uint8> command = s_ReadCommand;
        for (int shift = 0; shift < 32; shift += 8)
            command.push_back((uint8)(address >> shift));

        return ask(command);
    }

    // The player can measure the sticks again on a Switch. That range counts more than the one from the factory
    static StickRange AskForStickRange(const AskSwitchFn& ask, const StickMemory& stick) {
        std::vector<uint8> own = AskForMemory(ask, stick.OwnRange);
        bool hasOwn = own.size() >= s_OwnRangeStart && own[s_MemoryStart] == s_OwnRangeMark[0] && own[s_MemoryStart + 1] == s_OwnRangeMark[1];
        if (hasOwn)
            return ReadStickRange(own, s_OwnRangeStart);

        return ReadStickRange(AskForMemory(ask, stick.FactoryRange), s_FactoryRangeStart);
    }

    // It sends no inputs until it gets the start command, and again after each time it is plugged in
    std::optional<StickRanges> StartSwitch2Pro(const AskSwitchFn& ask) {
        StickRanges ranges = { AskForStickRange(ask, s_LeftStick), AskForStickRange(ask, s_RightStick) };

        std::vector<uint8> answer = ask(s_StartCommand);
        bool isStarted = answer.size() >= 2 && answer[0] == s_StartCommand[0] && answer[1] == s_IsAnswer;
        return isStarted ? std::optional(ranges) : std::nullopt;
    }
}
