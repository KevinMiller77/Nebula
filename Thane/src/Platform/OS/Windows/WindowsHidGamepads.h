#pragma once

#include <chrono>
#include <future>
#include <optional>
#include <unordered_map>

#include <Platform/HID/HidGamepads.h>

namespace Thane {
    class WindowsHidGamepads {
    public:
        WindowsHidGamepads();

        void Listen(void* window);
        void OnMessage(unsigned int message, uint64 wParam, int64 lParam);
        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        struct SwitchStart {
            std::future<std::optional<StickRanges>> Answer;
            float SecondsToNextTry = 0.0f;
        };

        void AddReports(int64 input);
        void FinishSwitchStarts(float passedSeconds);

        HidGamepads m_Gamepads;
        std::unordered_map<void*, SwitchStart> m_SwitchStarts;
        std::chrono::steady_clock::time_point m_LastFrame = std::chrono::steady_clock::now();
    };
}
