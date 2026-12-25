#include "HidGamepads.h"

#include <algorithm>
#include <utility>

namespace Thane {
    void HidGamepads::AddReport(const void* device, const HidProduct& product, const std::vector<uint8>& bytes) {
        std::optional<GamepadReport> report = ReadPlayStationReport(product, bytes);
        if (!report)
            return;

        Gamepad& gamepad = FindOrAdd(device);
        if (gamepad.LastReport.Buttons != report->Buttons)
            gamepad.ButtonChanges.push_back(report->Buttons);

        gamepad.LastReport = *report;
    }

    void HidGamepads::Remove(const void* device) {
        Gamepad* gamepad = Find(device);
        if (!gamepad)
            return;

        gamepad->Device = nullptr;
        gamepad->LastReport.LetGoOfEverything();
        gamepad->ButtonChanges.push_back(gamepad->LastReport.Buttons);
    }

    void HidGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        for (size_t i = 0; i < m_Gamepads.size(); i++) {
            int number = m_FirstNumber + (int)i;
            m_Tracker.SendChanges(number, m_Gamepads[i].LastReport.Sticks, send);

            for (const GamepadTracker::Amounts& change : std::exchange(m_Gamepads[i].ButtonChanges, {}))
                m_Tracker.SendChanges(number, change, send);
        }
    }

    HidGamepads::Gamepad* HidGamepads::Find(const void* device) {
        auto found = std::find_if(m_Gamepads.begin(), m_Gamepads.end(), [&](const Gamepad& gamepad) { return gamepad.Device == device; });
        return found == m_Gamepads.end() ? nullptr : &*found;
    }

    // A new gamepad takes the first free place, so one that is plugged in again usually keeps its number
    HidGamepads::Gamepad& HidGamepads::FindOrAdd(const void* device) {
        if (Gamepad* known = Find(device))
            return *known;

        Gamepad* place = Find(nullptr);
        if (!place)
            place = &m_Gamepads.emplace_back();

        place->Device = device;
        return *place;
    }
}
