#pragma once

#include <functional>
#include <map>

#include <Events/Event.h>
#include <Math/Math.h>

namespace Thane {
    class GamepadTracker {
    public:
        using Amounts = std::map<GamepadCode, Vec2f>;
        using EventCallbackFn = std::function<void(Event&)>;

        void SendIfNew(int gamepad, GamepadKind kind, const EventCallbackFn& send);
        void SendChanges(int gamepad, const Amounts& amounts, const EventCallbackFn& send);
        void SendLost(int gamepad, const EventCallbackFn& send);

    private:
        std::map<int, Amounts> m_SentAmounts;
    };
}
