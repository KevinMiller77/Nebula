#pragma once

#include <functional>
#include <optional>
#include <unordered_map>
#include <vector>

#include "GamepadReport.h"
#include "SwitchReport.h"

namespace Thane {
    struct HidDevice {
        HidProduct Product;

        uint64 Address = 0;
        bool IsBluetooth = false;

        StickRanges Ranges;
    };

    class HidGamepads {
    public:
        explicit HidGamepads(int firstNumber) : m_FirstNumber(firstNumber) {}

        bool IsKnown(const void* handle) const;
        void Add(const void* handle, const HidDevice& device);
        void Remove(const void* handle);
        void LetGoOfSwitchedOff(float passedSeconds, const std::function<bool(uint64 address)>& isConnected);

        void AddReport(const void* handle, const std::vector<uint8>& bytes);
        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        struct Connection {
            HidDevice Device;
            std::optional<size_t> Place;

            bool IsHeard = false;
            float QuietSeconds = 0.0f;
        };

        struct Gamepad {
            std::optional<GamepadKind> Kind;
            GamepadReport LastReport;
            std::vector<GamepadTracker::Amounts> ButtonChanges;
            bool IsLost = false;

            void LetGoOfEverything();
        };

        void Release(Connection& connection);

        const Connection* FindOtherConnection(const Connection& connection) const;
        bool IsReplacedByCable(const Connection& connection) const;

        size_t FindPlace(const Connection& connection);
        size_t FindFreePlace();

        int m_FirstNumber;
        std::unordered_map<const void*, Connection> m_Connections;
        std::vector<Gamepad> m_Gamepads;
        GamepadTracker m_Tracker;
    };
}
