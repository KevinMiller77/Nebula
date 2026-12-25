#include "SwitchProStart.h"

#include <algorithm>

namespace Thane {
    static constexpr uint8 s_CableReport = 0x80;
    static constexpr uint8 s_CableAnswer = 0x81;
    static constexpr uint8 s_Handshake = 0x02;
    static constexpr uint8 s_FastCable = 0x03;
    static constexpr uint8 s_StayOnCable = 0x04;

    static constexpr uint8 s_CommandReport = 0x01;
    static constexpr uint8 s_CommandAnswer = 0x21;
    static constexpr uint8 s_ChooseReport = 0x03;
    static constexpr uint8 s_ReadMemory = 0x10;
    static constexpr uint8 s_FullReport = 0x30;
    static const std::vector<uint8> s_NoRumble = { 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40 };

    static constexpr size_t s_AcceptedPlace = 13;
    static constexpr uint8 s_IsAccepted = 0x80;
    static constexpr size_t s_CommandPlace = 14;
    static constexpr size_t s_MemoryPlace = 20;
    static constexpr int s_MaxOtherReports = 60;

    static const std::vector<uint8> s_OwnRangeMark = { 0xB2, 0xA1 };
    static constexpr size_t s_RangeSize = 9;

    namespace {
        struct StickMemory {
            uint32 FactoryRange;
            uint32 OwnRange;

            size_t Middle;
            size_t ReachAbove;
            size_t ReachBelow;
        };
    }

    static constexpr StickMemory s_LeftStick = { 0x603D, 0x8010, 3, 0, 6 };
    static constexpr StickMemory s_RightStick = { 0x6046, 0x801B, 0, 6, 3 };

    using Bytes = std::vector<uint8>;

    static bool HasAt(const Bytes& report, size_t place, const Bytes& expected) {
        return report.size() >= place + expected.size() && std::equal(expected.begin(), expected.end(), report.begin() + place);
    }

    // Inputs can come in between, so the answer isn't always the next report
    static Bytes Ask(const SwitchProChannel& channel, const Bytes& question, const std::function<bool(const Bytes& report)>& isAnswer) {
        if (!channel.Send(question))
            return {};

        for (int i = 0; i < s_MaxOtherReports; i++) {
            Bytes report = channel.WaitForReport();
            if (report.empty() || isAnswer(report))
                return report;
        }

        return {};
    }

    static bool AskOnCable(const SwitchProChannel& channel, uint8 command) {
        return !Ask(channel, { s_CableReport, command }, [=](const Bytes& report) { return HasAt(report, 0, { s_CableAnswer, command }); }).empty();
    }

    static Bytes AskCommand(const SwitchProChannel& channel, uint8 command, const Bytes& details, const Bytes& echo) {
        Bytes question = { s_CommandReport, 0x00 };
        question.insert(question.end(), s_NoRumble.begin(), s_NoRumble.end());
        question.push_back(command);
        question.insert(question.end(), details.begin(), details.end());

        Bytes answer = Ask(channel, question, [&](const Bytes& report) { return HasAt(report, 0, { s_CommandAnswer }) && HasAt(report, s_CommandPlace, echo); });
        return !answer.empty() && (answer[s_AcceptedPlace] & s_IsAccepted) ? answer : Bytes();
    }

    static Bytes AskForMemory(const SwitchProChannel& channel, uint32 address, size_t size) {
        Bytes place = { (uint8)address, (uint8)(address >> 8), (uint8)(address >> 16), (uint8)(address >> 24), (uint8)size };
        Bytes echo = { s_ReadMemory };
        echo.insert(echo.end(), place.begin(), place.end());

        Bytes answer = AskCommand(channel, s_ReadMemory, place, echo);
        if (answer.size() < s_MemoryPlace + size)
            return {};

        return Bytes(answer.begin() + s_MemoryPlace, answer.begin() + s_MemoryPlace + size);
    }

    // The two sticks store their middle and their ends in a different order
    static StickRange SortRange(const Bytes& memory, const StickMemory& stick) {
        if (memory.size() < s_RangeSize)
            return {};

        Bytes sorted;
        for (size_t pair : { stick.Middle, stick.ReachAbove, stick.ReachBelow })
            sorted.insert(sorted.end(), memory.begin() + pair, memory.begin() + pair + 3);

        return ReadStickRange(sorted, 0);
    }

    // The player can measure the sticks again on a Switch. That range counts more than the one from the factory
    static StickRange AskForStickRange(const SwitchProChannel& channel, const StickMemory& stick) {
        Bytes own = AskForMemory(channel, stick.OwnRange, s_OwnRangeMark.size() + s_RangeSize);
        if (HasAt(own, 0, s_OwnRangeMark))
            return SortRange(Bytes(own.begin() + s_OwnRangeMark.size(), own.end()), stick);

        return SortRange(AskForMemory(channel, stick.FactoryRange, s_RangeSize), stick);
    }

    // On a cable it needs a greeting first, or it goes on over Bluetooth. Then it is told to send all of its inputs all the time
    std::optional<StickRanges> StartSwitchPro(const SwitchProChannel& channel, bool isBluetooth) {
        if (!isBluetooth) {
            bool isGreeted = AskOnCable(channel, s_Handshake) && AskOnCable(channel, s_FastCable) && AskOnCable(channel, s_Handshake);
            if (!isGreeted || !channel.Send({ s_CableReport, s_StayOnCable }))
                return std::nullopt;
        }

        StickRanges ranges = { AskForStickRange(channel, s_LeftStick), AskForStickRange(channel, s_RightStick) };
        bool isStarted = !AskCommand(channel, s_ChooseReport, { s_FullReport }, { s_ChooseReport }).empty();
        return isStarted ? std::optional(ranges) : std::nullopt;
    }
}
