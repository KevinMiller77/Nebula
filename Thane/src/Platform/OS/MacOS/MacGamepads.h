#pragma once

#include <vector>

#include <Events/GamepadTracker.h>

namespace GC { class Controller; }

namespace Thane {
    class MacGamepads {
    public:
        MacGamepads();
        ~MacGamepads();

        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        void RemoveUnplugged(const std::vector<GC::Controller*>& pluggedIn, const GamepadTracker::EventCallbackFn& send);
        void AddNew(const std::vector<GC::Controller*>& pluggedIn);

        std::vector<GC::Controller*> m_Controllers;
        GamepadTracker m_Tracker;
    };
}
