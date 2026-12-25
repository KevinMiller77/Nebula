#include "SwitchStarter.h"

#include <chrono>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_RetrySeconds = 1.0f;

    void SwitchStarter::Begin(const void* handle, const HidDevice& device, const StartFn& start) {
        if (!IsStarting(handle))
            m_Attempts[handle] = { device, start, std::async(std::launch::async, start) };
    }

    void SwitchStarter::Cancel(const void* handle) {
        m_Attempts.erase(handle);
    }

    bool SwitchStarter::IsStarting(const void* handle) const {
        return m_Attempts.count(handle) > 0;
    }

    // Another program, such as Steam, can keep us from starting it. Then it is read with the usual ranges, and we go on trying
    void SwitchStarter::AddStarted(HidGamepads& gamepads, float passedSeconds) {
        for (auto next = m_Attempts.begin(); next != m_Attempts.end();) {
            auto current = next++;
            auto& [handle, attempt] = *current;

            if (!attempt.Answer.valid()) {
                attempt.SecondsToNextTry -= passedSeconds;
                if (attempt.SecondsToNextTry <= 0.0f)
                    attempt.Answer = std::async(std::launch::async, attempt.Start);
                continue;
            }

            if (attempt.Answer.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                continue;

            std::optional<StickRanges> ranges = attempt.Answer.get();
            if (ranges) {
                attempt.Device.Ranges = *ranges;
                gamepads.Add(handle, attempt.Device);
                m_Attempts.erase(current);
                continue;
            }

            attempt.SecondsToNextTry = s_RetrySeconds;
            if (!gamepads.IsKnown(handle)) {
                LOG_ERR("[Gamepads] Can't start a Switch gamepad. Another program may be using it\n");
                gamepads.Add(handle, attempt.Device);
            }
        }
    }
}
