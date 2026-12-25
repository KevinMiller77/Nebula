#pragma once

#include <vector>

#include <Core/Ref.h>
#include <Events/GamepadTracker.h>

namespace GC { class Controller; }

namespace Thane {
    class MacGamepads {
    public:
        MacGamepads();
        ~MacGamepads();

        void SendInputs(const GamepadTracker::EventCallbackFn& send);

    private:
        struct Gamepad {
            GC::Controller* Controller = nullptr;
            GamepadKind Kind = GamepadKind::Xbox;
            Ref<std::vector<GamepadTracker::Amounts>> ButtonChanges;
        };

        static void ReleaseController(Gamepad& gamepad);

        void RemoveUnplugged(const std::vector<GC::Controller*>& pluggedIn, const GamepadTracker::EventCallbackFn& send);
        void AddNew(const std::vector<GC::Controller*>& pluggedIn);
        std::vector<Gamepad>::iterator FindPlace(const GC::Controller* controller);

        std::vector<Gamepad> m_Gamepads;
        GamepadTracker m_Tracker;
    };
}
