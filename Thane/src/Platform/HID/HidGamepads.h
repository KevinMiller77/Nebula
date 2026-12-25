#pragma once

#include <vector>

#include "PlayStationReport.h"

namespace Thane {
    class HidGamepads {
    public:
        explicit HidGamepads(int firstNumber) : m_FirstNumber(firstNumber) {}

        void AddReport(const void* device, const HidProduct& product, const std::vector<uint8>& bytes);
        void Remove(const void* device);

        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        struct Gamepad {
            const void* Device = nullptr;

            GamepadReport LastReport;
            std::vector<GamepadTracker::Amounts> ButtonChanges;
        };

        Gamepad* Find(const void* device);
        Gamepad& FindOrAdd(const void* device);

        int m_FirstNumber;
        std::vector<Gamepad> m_Gamepads;
        GamepadTracker m_Tracker;
    };
}
