#pragma once

#include <optional>

#include <Core/ThaneCommon.h>
#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitch2ProOnCable(uint64 inputDeviceId);
}
