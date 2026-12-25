#pragma once

#include <optional>
#include <string>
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

    std::optional<uint8> FindAddressReport(const HidProduct& product);
    uint64 ReadGamepadAddress(const std::vector<uint8>& addressReport);
    uint64 ParseGamepadAddress(const std::wstring& serialNumber);

    std::optional<GamepadReport> ReadPlayStationReport(const HidProduct& product, const std::vector<uint8>& bytes);
}
