#include "HidGamepads.h"

#include <algorithm>
#include <utility>

#include "PlayStationReport.h"

namespace Thane {
    static constexpr float s_SuspiciousQuietSeconds = 0.5f;

    static std::optional<GamepadReport> ReadReport(const HidDevice& device, const std::vector<uint8>& bytes) {
        std::optional<GamepadReport> report = ReadSwitchReport(device.Product, bytes, device.Ranges);
        return report ? report : ReadPlayStationReport(device.Product, bytes);
    }

    static GamepadKind FindKind(const HidProduct& product) {
        return IsSwitchPro(product) || IsSwitch2Pro(product) ? GamepadKind::Switch : GamepadKind::PlayStation;
    }

    bool HidGamepads::IsKnown(const void* handle) const {
        return m_Connections.count(handle) > 0;
    }

    void HidGamepads::Add(const void* handle, const HidDevice& device) {
        m_Connections[handle].Device = device;
    }

    void HidGamepads::Remove(const void* handle) {
        auto found = m_Connections.find(handle);
        if (found == m_Connections.end())
            return;

        Release(found->second);
        m_Connections.erase(found);
    }

    // For a system that doesn't say when a Bluetooth gamepad is switched off. A gamepad that is on sends all the time
    void HidGamepads::LetGoOfSwitchedOff(float passedSeconds, const std::function<bool(uint64 address)>& isConnected) {
        for (auto& [handle, connection] : m_Connections) {
            bool isHeard = std::exchange(connection.IsHeard, false);
            bool canAsk = connection.Place && connection.Device.IsBluetooth && connection.Device.Address != 0;
            if (isHeard || !canAsk || IsReplacedByCable(connection)) {
                connection.QuietSeconds = 0.0f;
                continue;
            }

            connection.QuietSeconds += passedSeconds;
            if (connection.QuietSeconds < s_SuspiciousQuietSeconds)
                continue;

            connection.QuietSeconds = 0.0f;
            if (!isConnected(connection.Device.Address))
                Release(connection);
        }
    }

    void HidGamepads::AddReport(const void* handle, const std::vector<uint8>& bytes) {
        auto found = m_Connections.find(handle);
        if (found == m_Connections.end())
            return;

        Connection& connection = found->second;
        std::optional<GamepadReport> report = ReadReport(connection.Device, bytes);
        if (!report || IsReplacedByCable(connection))
            return;

        if (!connection.Place)
            connection.Place = FindPlace(connection);

        Gamepad& gamepad = m_Gamepads[*connection.Place];
        if (gamepad.LastReport.Buttons != report->Buttons)
            gamepad.ButtonChanges.push_back(report->Buttons);

        gamepad.Kind = FindKind(connection.Device.Product);
        gamepad.LastReport = *report;
        connection.IsHeard = true;
    }

    void HidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        for (size_t i = 0; i < m_Gamepads.size(); i++) {
            int number = m_FirstNumber + (int)i;
            if (!m_Gamepads[i].Kind)
                continue;

            m_Tracker.SendIfNew(number, *m_Gamepads[i].Kind, send);
            m_Tracker.SendChanges(number, m_Gamepads[i].LastReport.Sticks, send);

            for (const GamepadTracker::Amounts& change : std::exchange(m_Gamepads[i].ButtonChanges, {}))
                m_Tracker.SendChanges(number, change, send);

            if (m_Gamepads[i].IsLost) {
                m_Tracker.SendLost(number, send);
                m_Gamepads[i] = {};
            }
        }
    }

    void HidGamepads::Gamepad::LetGoOfEverything() {
        LastReport.LetGoOfEverything();
        ButtonChanges.push_back(LastReport.Buttons);
    }

    void HidGamepads::Release(Connection& connection) {
        bool isInUse = connection.Place && !IsReplacedByCable(connection);
        if (isInUse && FindOtherConnection(connection))
            m_Gamepads[*connection.Place].LetGoOfEverything();
        else if (isInUse)
            m_Gamepads[*connection.Place].IsLost = true;

        connection.Place = std::nullopt;
    }

    // A gamepad can be on a cable and on Bluetooth at once. Both have its address
    const HidGamepads::Connection* HidGamepads::FindOtherConnection(const Connection& connection) const {
        const HidDevice& device = connection.Device;
        for (const auto& [handle, other] : m_Connections) {
            if (device.Address != 0 && other.Device.Address == device.Address && other.Device.IsBluetooth != device.IsBluetooth && other.Place)
                return &other;
        }

        return nullptr;
    }

    bool HidGamepads::IsReplacedByCable(const Connection& connection) const {
        return connection.Device.IsBluetooth && FindOtherConnection(connection);
    }

    size_t HidGamepads::FindPlace(const Connection& connection) {
        const Connection* other = FindOtherConnection(connection);
        return other ? *other->Place : FindFreePlace();
    }

    // The place of a lost gamepad is free once its loss was sent
    size_t HidGamepads::FindFreePlace() {
        for (size_t place = 0; place < m_Gamepads.size(); place++) {
            auto isHere = [&](const auto& known) { return known.second.Place == place; };
            if (!m_Gamepads[place].IsLost && std::none_of(m_Connections.begin(), m_Connections.end(), isHere))
                return place;
        }

        m_Gamepads.emplace_back();
        return m_Gamepads.size() - 1;
    }
}
