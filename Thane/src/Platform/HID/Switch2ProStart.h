#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <Core/ThaneCommon.h>

#include "SwitchReport.h"

namespace Thane {
    using AskSwitchFn = std::function<std::vector<uint8>(const std::vector<uint8>& command)>;

    std::optional<StickRanges> StartSwitch2Pro(const AskSwitchFn& ask);
}
