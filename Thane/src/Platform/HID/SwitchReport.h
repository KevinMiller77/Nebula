#pragma once

#include <optional>
#include <vector>

#include <Core/ThaneCommon.h>

#include "GamepadReport.h"

namespace Thane {
    inline constexpr HidProduct SwitchProProduct = { 0x057E, 0x2009 };
    inline constexpr HidProduct Switch2ProProduct = { 0x057E, 0x2069 };

    struct StickRange {
        Vec2f Middle = { 2048.0f, 2048.0f };
        Vec2f ReachAbove = { 1600.0f, 1600.0f };
        Vec2f ReachBelow = { 1600.0f, 1600.0f };
    };

    struct StickRanges {
        StickRange Left;
        StickRange Right;
    };

    bool IsSwitchPro(const HidProduct& product);
    bool IsSwitch2Pro(const HidProduct& product);
    bool IsShortSwitchReport(const std::vector<uint8>& bytes);

    StickRange ReadStickRange(const std::vector<uint8>& bytes, size_t start);
    std::optional<GamepadReport> ReadSwitchReport(const HidProduct& product, const std::vector<uint8>& bytes, const StickRanges& ranges);
}
