#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <Core/ThaneCommon.h>

#include "SwitchReport.h"

namespace Thane {
    struct SwitchProChannel {
        std::function<bool(const std::vector<uint8>& report)> Send;
        std::function<std::vector<uint8>()> WaitForReport;
    };

    std::optional<StickRanges> StartSwitchPro(const SwitchProChannel& channel, bool isBluetooth);
}
