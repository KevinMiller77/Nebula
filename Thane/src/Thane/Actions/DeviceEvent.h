#pragma once

#include <Events/InputCodes.h>

namespace Thane {
    struct DeviceChanged {
        InputDevice Device = InputDevice::KeyboardAndMouse;
        int Gamepad = 0;
    };

    struct DeviceLost {
        int Gamepad = 0;
        bool WasInUse = false;
    };
}
