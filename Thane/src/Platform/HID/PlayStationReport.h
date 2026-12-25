#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Core/ThaneCommon.h>

#include "GamepadReport.h"

namespace Thane {
    std::optional<uint8> FindAddressReport(const HidProduct& product);
    uint64 ReadGamepadAddress(const std::vector<uint8>& addressReport);
    uint64 ParseGamepadAddress(const std::wstring& serialNumber);

    std::optional<GamepadReport> ReadPlayStationReport(const HidProduct& product, const std::vector<uint8>& bytes);
}
