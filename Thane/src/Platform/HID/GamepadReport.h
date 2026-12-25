#pragma once

#include <vector>

#include <Core/ThaneCommon.h>
#include <Events/GamepadTracker.h>

namespace Thane {
    struct HidProduct {
        int Vendor = 0;
        int Product = 0;
    };

    struct ReportButton {
        GamepadCode Input;
        size_t Byte;
        int Bit;
    };

    struct GamepadReport {
        GamepadTracker::Amounts Sticks;
        GamepadTracker::Amounts Buttons;

        void ReadButtons(const uint8* bytes, const std::vector<ReportButton>& buttons);
        void LetGoOfEverything();
    };
}
