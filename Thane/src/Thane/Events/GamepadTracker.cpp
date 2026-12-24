#include "GamepadTracker.h"

#include <Events/GamepadEvent.h>

namespace Thane {
    void GamepadTracker::SendChanges(int gamepad, const Amounts& amounts, const EventCallbackFn& send) {
        for (const auto& [input, amount] : amounts) {
            Vec2f& sent = m_SentAmounts[gamepad][input];
            if (sent == amount)
                continue;

            sent = amount;
            GamepadInputEvent event(gamepad, input, amount);
            send(event);
        }
    }

    void GamepadTracker::SendRelease(int gamepad, const EventCallbackFn& send) {
        Amounts atRest = m_SentAmounts[gamepad];
        for (auto& [input, amount] : atRest)
            amount = Vec2f(0.0f, 0.0f);

        SendChanges(gamepad, atRest, send);
    }
}
