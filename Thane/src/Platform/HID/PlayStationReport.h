#pragma once

#include <optional>
#include <vector>

#include <Core/ThaneCommon.h>
#include <Events/GamepadTracker.h>

namespace Thane {
    struct HidProduct {
        int Vendor = 0;
        int Product = 0;
    };

    struct GamepadReport {
        GamepadTracker::Amounts Sticks;
        GamepadTracker::Amounts Buttons;

        void LetGoOfEverything();
    };

    std::optional<GamepadReport> ReadPlayStationReport(const HidProduct& product, const std::vector<uint8>& bytes);
}
