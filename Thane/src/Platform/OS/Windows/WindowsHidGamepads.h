#pragma once

#include <chrono>

#include <Platform/HID/HidGamepads.h>
#include <Platform/HID/SwitchStarter.h>

namespace Thane {
    class WindowsHidGamepads {
    public:
        WindowsHidGamepads();

        void Listen(void* window);
        void OnMessage(unsigned int message, uint64 wParam, int64 lParam);
        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        void AddReports(int64 input);
        void BeginSwitchStart(void* handle);

        HidGamepads m_Gamepads;
        SwitchStarter m_Starter;
        std::chrono::steady_clock::time_point m_LastFrame = std::chrono::steady_clock::now();
    };
}
