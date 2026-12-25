#pragma once

#include <chrono>
#include <unordered_map>
#include <vector>

#include <Platform/HID/HidGamepads.h>
#include <Platform/HID/SwitchStarter.h>

struct __IOHIDManager;
struct __IOHIDDevice;

namespace Thane {
    class MacHidGamepads {
    public:
        MacHidGamepads();
        ~MacHidGamepads();

        MacHidGamepads(const MacHidGamepads&) = delete;
        MacHidGamepads& operator=(const MacHidGamepads&) = delete;

        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        static void OnPluggedIn(void* gamepads, int result, void* sender, __IOHIDDevice* device);
        static void OnUnplugged(void* gamepads, int result, void* sender, __IOHIDDevice* device);

        __IOHIDManager* m_Manager = nullptr;
        std::unordered_map<const void*, std::vector<uint8>> m_ReportBuffers;

        HidGamepads m_Gamepads;
        SwitchStarter m_Starter;
        std::chrono::steady_clock::time_point m_LastFrame = std::chrono::steady_clock::now();
    };
}
