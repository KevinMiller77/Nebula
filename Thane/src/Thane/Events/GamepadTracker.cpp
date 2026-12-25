#include "GamepadTracker.h"

#include <Events/GamepadEvent.h>

namespace Thane {
    void GamepadTracker::SendIfNew(int gamepad, GamepadKind kind, const EventCallbackFn& send) {
        bool isNew = m_SentAmounts.insert({ gamepad, {} }).second;
        if (!isNew)
            return;

        GamepadFoundEvent event(gamepad, kind);
        send(event);
    }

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

    // The loss goes first, so that nobody takes the releases after it for the player letting go
    void GamepadTracker::SendLost(int gamepad, const EventCallbackFn& send) {
        auto known = m_SentAmounts.find(gamepad);
        if (known == m_SentAmounts.end())
            return;

        GamepadLostEvent event(gamepad);
        send(event);

        Amounts atRest = known->second;
        for (auto& [input, amount] : atRest)
            amount = Vec2f(0.0f, 0.0f);

        SendChanges(gamepad, atRest, send);
        m_SentAmounts.erase(gamepad);
    }
}
