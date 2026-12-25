#include "SwitchReport.h"

#include <algorithm>

namespace Thane {
    static constexpr uint8 s_ShortReport = 0x3F;

    static constexpr size_t s_ButtonsStart = 3;
    static constexpr size_t s_LeftStickStart = 6;
    static constexpr size_t s_RightStickStart = 9;

    static constexpr size_t s_RangeSize = 9;
    static constexpr float s_HighestPlace = 4095.0f;

    struct DirectionBits {
        size_t Byte;
        int Up;
        int Right;
        int Down;
        int Left;
    };

    struct SwitchLayout {
        int Product;
        uint8 Report;
        size_t SmallestSize;

        DirectionBits Directions;
        std::vector<ReportButton> Buttons;
    };

    static const SwitchLayout s_SwitchProLayout = { SwitchProProduct.Product, 0x30, 12, { 2, 1, 2, 0, 3 }, {
        { GamepadCode::West, 0, 0 }, { GamepadCode::North, 0, 1 }, { GamepadCode::South, 0, 2 }, { GamepadCode::East, 0, 3 },
        { GamepadCode::LeftShoulder, 2, 6 }, { GamepadCode::RightShoulder, 0, 6 },
        { GamepadCode::LeftTrigger, 2, 7 }, { GamepadCode::RightTrigger, 0, 7 },
        { GamepadCode::Select, 1, 0 }, { GamepadCode::Start, 1, 1 },
        { GamepadCode::LeftStickPress, 1, 3 }, { GamepadCode::RightStickPress, 1, 2 }
    } };

    static const SwitchLayout s_Switch2ProLayout = { Switch2ProProduct.Product, 0x09, 64, { 1, 3, 1, 0, 2 }, {
        { GamepadCode::South, 0, 0 }, { GamepadCode::East, 0, 1 }, { GamepadCode::West, 0, 2 }, { GamepadCode::North, 0, 3 },
        { GamepadCode::LeftShoulder, 1, 4 }, { GamepadCode::RightShoulder, 0, 4 },
        { GamepadCode::LeftTrigger, 1, 5 }, { GamepadCode::RightTrigger, 0, 5 },
        { GamepadCode::Select, 1, 6 }, { GamepadCode::Start, 0, 6 },
        { GamepadCode::LeftStickPress, 1, 7 }, { GamepadCode::RightStickPress, 0, 7 }
    } };

    static const SwitchLayout* FindLayout(const HidProduct& product, const std::vector<uint8>& bytes) {
        for (const SwitchLayout* layout : { &s_SwitchProLayout, &s_Switch2ProLayout }) {
            bool isProduct = product.Vendor == SwitchProProduct.Vendor && product.Product == layout->Product;
            if (isProduct && bytes.size() >= layout->SmallestSize && bytes.front() == layout->Report)
                return layout;
        }

        return nullptr;
    }

    static Vec2f ReadDirectionPad(const uint8* buttons, const DirectionBits& directions) {
        auto readBit = [&](int bit) { return (float)((buttons[directions.Byte] >> bit) & 1); };
        return { readBit(directions.Right) - readBit(directions.Left), readBit(directions.Up) - readBit(directions.Down) };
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

    bool IsSwitchPro(const HidProduct& product) {
        return product.Vendor == SwitchProProduct.Vendor && product.Product == SwitchProProduct.Product;
    }

    bool IsSwitch2Pro(const HidProduct& product) {
        return product.Vendor == Switch2ProProduct.Vendor && product.Product == Switch2ProProduct.Product;
    }

    // A Switch Pro on Bluetooth sends these until it is started, and again after it was off
    bool IsShortSwitchReport(const std::vector<uint8>& bytes) {
        return !bytes.empty() && bytes.front() == s_ShortReport;
    }

    // Where the gamepad's own stick rests and how far it goes. A range that can't be right gives the usual one
    StickRange ReadStickRange(const std::vector<uint8>& bytes, size_t start) {
        if (bytes.size() < start + s_RangeSize)
            return {};

        const uint8* pairs = &bytes[start];
        StickRange range = { ReadNumberPair(pairs), ReadNumberPair(pairs + 3), ReadNumberPair(pairs + 6) };

        bool isPossible = IsPossibleRange(range.Middle.X, range.ReachAbove.X, range.ReachBelow.X)
            && IsPossibleRange(range.Middle.Y, range.ReachAbove.Y, range.ReachBelow.Y);
        return isPossible ? range : StickRange();
    }

    std::optional<GamepadReport> ReadSwitchReport(const HidProduct& product, const std::vector<uint8>& bytes, const StickRanges& ranges) {
        const SwitchLayout* layout = FindLayout(product, bytes);
        if (!layout)
            return std::nullopt;

        const uint8* buttons = &bytes[s_ButtonsStart];

        GamepadReport report;
        report.Sticks = {
            { GamepadCode::LeftStick, ReadStick(&bytes[s_LeftStickStart], ranges.Left) },
            { GamepadCode::RightStick, ReadStick(&bytes[s_RightStickStart], ranges.Right) }
        };
        report.Buttons = { { GamepadCode::DPad, ReadDirectionPad(buttons, layout->Directions) } };
        report.ReadButtons(buttons, layout->Buttons);

        return report;
    }
}
