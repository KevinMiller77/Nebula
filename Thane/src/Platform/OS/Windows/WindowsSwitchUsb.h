#pragma once

#include <optional>
#include <string>

#include <Platform/HID/SwitchReport.h>

namespace Thane {
    std::optional<StickRanges> StartSwitch2ProOnCable(const std::wstring& inputPath);
}
