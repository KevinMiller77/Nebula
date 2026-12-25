#include "HidGamepads.h"

#include <algorithm>
#include <utility>

namespace Thane {
    bool HidGamepads::IsKnown(const void* handle) const {
        return m_Connections.count(handle) > 0;
    }

    void HidGamepads::Add(const void* handle, const HidDevice& device) {
        m_Connections[handle] = { device, std::nullopt };
    }

    void HidGamepads::Remove(const void* handle) {
        auto found = m_Connections.find(handle);
        if (found == m_Connections.end())
            return;

        const Connection& connection = found->second;
        if (connection.Place && !IsReplacedByCable(connection))
            m_Gamepads[*connection.Place].LetGoOfEverything();

        m_Connections.erase(found);
    }

    void HidGamepads::AddReport(const void* handle, const std::vector<uint8>& bytes) {
        auto found = m_Connections.find(handle);
        if (found == m_Connections.end())
            return;

        Connection& connection = found->second;
        std::optional<GamepadReport> report = ReadPlayStationReport(connection.Device.Product, bytes);
        if (!report || IsReplacedByCable(connection))
            return;

        if (!connection.Place)
            connection.Place = FindPlace(connection);

        Gamepad& gamepad = m_Gamepads[*connection.Place];
        if (gamepad.LastReport.Buttons != report->Buttons)
            gamepad.ButtonChanges.push_back(report->Buttons);

        gamepad.LastReport = *report;
    }

    void HidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        for (size_t i = 0; i < m_Gamepads.size(); i++) {
            int number = m_FirstNumber + (int)i;
            m_Tracker.SendChanges(number, m_Gamepads[i].LastReport.Sticks, send);

            for (const GamepadTracker::Amounts& change : std::exchange(m_Gamepads[i].ButtonChanges, {}))
                m_Tracker.SendChanges(number, change, send);
        }
    }

    void HidGamepads::Gamepad::LetGoOfEverything() {
        LastReport.LetGoOfEverything();
        ButtonChanges.push_back(LastReport.Buttons);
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

    size_t HidGamepads::FindFreePlace() {
        for (size_t place = 0; place < m_Gamepads.size(); place++) {
            auto isHere = [&](const auto& known) { return known.second.Place == place; };
            if (std::none_of(m_Connections.begin(), m_Connections.end(), isHere))
                return place;
        }

        m_Gamepads.emplace_back();
        return m_Gamepads.size() - 1;
    }
}
