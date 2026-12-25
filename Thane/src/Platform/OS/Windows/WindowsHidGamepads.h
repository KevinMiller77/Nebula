#pragma once

#include <Platform/HID/HidGamepads.h>

namespace Thane {
    class WindowsHidGamepads {
    public:
        WindowsHidGamepads();

        void Listen(void* window);
        void OnMessage(unsigned int message, uint64 wParam, int64 lParam);
        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        HidGamepads m_Gamepads;
    };
}
