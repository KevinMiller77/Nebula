#include "SwitchReport.h"

#include <algorithm>

namespace Thane {
    static constexpr int s_Nintendo = 0x057E;
    static constexpr int s_Switch2Pro = 0x2069;

    static constexpr uint8 s_InputReport = 0x09;
    static constexpr size_t s_InputSize = 64;

    static constexpr size_t s_ButtonsStart = 3;
    static constexpr size_t s_LeftStickStart = 6;
    static constexpr size_t s_RightStickStart = 9;

    static constexpr size_t s_RangeStart = 56;
    static constexpr size_t s_RangeSize = 9;
    static constexpr float s_HighestPlace = 4095.0f;

    static const std::vector<ReportButton> s_Buttons = {
        { GamepadCode::South, 0, 0 }, { GamepadCode::East, 0, 1 }, { GamepadCode::West, 0, 2 }, { GamepadCode::North, 0, 3 },
        { GamepadCode::LeftShoulder, 1, 4 }, { GamepadCode::RightShoulder, 0, 4 },
        { GamepadCode::LeftTrigger, 1, 5 }, { GamepadCode::RightTrigger, 0, 5 },
        { GamepadCode::Select, 1, 6 }, { GamepadCode::Start, 0, 6 },
        { GamepadCode::LeftStickPress, 1, 7 }, { GamepadCode::RightStickPress, 0, 7 }
    };

    static Vec2f ReadDirectionPad(uint8 buttons) {
        auto readBit = [buttons](int bit) { return (float)((buttons >> bit) & 1); };

        float down = readBit(0);
        float right = readBit(1);
        float left = readBit(2);
        float up = readBit(3);

        return { right - left, up - down };
    }

    // Two numbers of 12 bits share three bytes
    static Vec2f ReadNumberPair(const uint8* bytes) {
        return { (float)(bytes[0] | (bytes[1] & 0x0F) << 8), (float)(bytes[1] >> 4 | bytes[2] << 4) };
    }

    static float ScaleAxis(float place, float middle, float reachAbove, float reachBelow) {
        float distance = place - middle;
        return std::clamp(distance / (distance > 0.0f ? reachAbove : reachBelow), -1.0f, 1.0f);
    }

    static Vec2f ReadStick(const uint8* bytes, const StickRange& range) {
        Vec2f place = ReadNumberPair(bytes);
        return {
            ScaleAxis(place.X, range.Middle.X, range.ReachAbove.X, range.ReachBelow.X),
            ScaleAxis(place.Y, range.Middle.Y, range.ReachAbove.Y, range.ReachBelow.Y)
        };
    }

    static bool IsPossibleRange(float middle, float reachAbove, float reachBelow) {
        return reachAbove > 0.0f && reachBelow > 0.0f && middle + reachAbove <= s_HighestPlace && middle - reachBelow >= 0.0f;
    }

    bool IsSwitch2Pro(const HidProduct& product) {
        return product.Vendor == s_Nintendo && product.Product == s_Switch2Pro;
    }

    // Where the gamepad's own stick rests and how far it goes. A range that can't be right gives the usual one
    StickRange ReadStickRange(const std::vector<uint8>& memoryAnswer) {
        if (memoryAnswer.size() < s_RangeStart + s_RangeSize)
            return {};

        const uint8* bytes = &memoryAnswer[s_RangeStart];
        StickRange range = { ReadNumberPair(bytes), ReadNumberPair(bytes + 3), ReadNumberPair(bytes + 6) };

        bool isPossible = IsPossibleRange(range.Middle.X, range.ReachAbove.X, range.ReachBelow.X)
            && IsPossibleRange(range.Middle.Y, range.ReachAbove.Y, range.ReachBelow.Y);
        return isPossible ? range : StickRange();
    }

    std::optional<GamepadReport> ReadSwitchReport(const HidProduct& product, const std::vector<uint8>& bytes, const StickRanges& ranges) {
        if (!IsSwitch2Pro(product) || bytes.size() < s_InputSize || bytes.front() != s_InputReport)
            return std::nullopt;

        const uint8* buttons = &bytes[s_ButtonsStart];

        GamepadReport report;
        report.Sticks = {
            { GamepadCode::LeftStick, ReadStick(&bytes[s_LeftStickStart], ranges.Left) },
            { GamepadCode::RightStick, ReadStick(&bytes[s_RightStickStart], ranges.Right) }
        };
        report.Buttons = { { GamepadCode::DPad, ReadDirectionPad(buttons[1]) } };
        report.ReadButtons(buttons, s_Buttons);

        return report;
    }
}
