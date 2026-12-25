#pragma once

#include <functional>

#include <Events/GamepadTracker.h>

struct _XINPUT_STATE;

namespace Thane {
    class WindowsGamepads {
    public:
        using ReadSlotFn = std::function<unsigned long(unsigned long slot, _XINPUT_STATE* state)>;

        WindowsGamepads();
        explicit WindowsGamepads(const ReadSlotFn& readSlot);

        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        ReadSlotFn m_ReadSlot;
        GamepadTracker m_Tracker;
    };
}
