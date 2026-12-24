#include "MacGamepads.h"

#include <algorithm>
#include <map>

#include <GameController/GameController.hpp>

namespace Thane {
    static std::map<GamepadCode, GC::ButtonInput*> FindButtons(const GC::ExtendedGamepad* gamepad) {
        std::map<GamepadCode, GC::ButtonInput*> buttons = {
            { GamepadCode::South, gamepad->buttonA() }, { GamepadCode::East, gamepad->buttonB() },
            { GamepadCode::West, gamepad->buttonX() }, { GamepadCode::North, gamepad->buttonY() },
            { GamepadCode::LeftShoulder, gamepad->leftShoulder() }, { GamepadCode::RightShoulder, gamepad->rightShoulder() },
            { GamepadCode::LeftTrigger, gamepad->leftTrigger() }, { GamepadCode::RightTrigger, gamepad->rightTrigger() },
            { GamepadCode::Start, gamepad->buttonMenu() }, { GamepadCode::Select, gamepad->buttonOptions() },
            { GamepadCode::LeftStickPress, gamepad->leftThumbstickButton() }, { GamepadCode::RightStickPress, gamepad->rightThumbstickButton() }
        };

        for (auto button = buttons.begin(); button != buttons.end();)
            button = button->second ? std::next(button) : buttons.erase(button);

        return buttons;
    }

    static Vec2f ReadDirectionPad(const GC::DirectionPad* pad) {
        return { pad->xAxis()->value(), pad->yAxis()->value() };
    }

    static GamepadTracker::Amounts ReadAmounts(const GC::ExtendedGamepad* gamepad) {
        GamepadTracker::Amounts amounts = {
            { GamepadCode::DPad, ReadDirectionPad(gamepad->dpad()) },
            { GamepadCode::LeftStick, ReadDirectionPad(gamepad->leftThumbstick()) },
            { GamepadCode::RightStick, ReadDirectionPad(gamepad->rightThumbstick()) }
        };

        for (const auto& [input, button] : FindButtons(gamepad))
            amounts[input] = { button->value(), 0.0f };

        return amounts;
    }

    static std::vector<GC::Controller*> FindPluggedIn() {
        NS::Array* controllers = GC::Controller::controllers();

        std::vector<GC::Controller*> pluggedIn;
        for (NS::UInteger i = 0; i < controllers->count(); i++) {
            GC::Controller* controller = controllers->object<GC::Controller>(i);
            if (controller->extendedGamepad())
                pluggedIn.push_back(controller);
        }

        return pluggedIn;
    }

    static bool Contains(const std::vector<GC::Controller*>& controllers, GC::Controller* wanted) {
        return std::find(controllers.begin(), controllers.end(), wanted) != controllers.end();
    }

    MacGamepads::MacGamepads() {
        GC::Controller::setShouldMonitorBackgroundEvents(true);
    }

    MacGamepads::~MacGamepads() {
        for (GC::Controller* controller : m_Controllers) {
            if (controller)
                controller->release();
        }
    }

    void MacGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        std::vector<GC::Controller*> pluggedIn = FindPluggedIn();
        RemoveUnplugged(pluggedIn, send);
        AddNew(pluggedIn);

        for (size_t i = 0; i < m_Controllers.size(); i++) {
            if (m_Controllers[i])
                m_Tracker.SendChanges((int)i, ReadAmounts(m_Controllers[i]->extendedGamepad()), send);
        }
    }

    void MacGamepads::RemoveUnplugged(const std::vector<GC::Controller*>& pluggedIn, const GamepadTracker::EventCallbackFn& send) {
        for (size_t i = 0; i < m_Controllers.size(); i++) {
            GC::Controller*& controller = m_Controllers[i];
            if (!controller || Contains(pluggedIn, controller))
                continue;

            controller->release();
            controller = nullptr;
            m_Tracker.SendRelease((int)i, send);
        }
    }

    void MacGamepads::AddNew(const std::vector<GC::Controller*>& pluggedIn) {
        for (GC::Controller* controller : pluggedIn) {
            if (Contains(m_Controllers, controller))
                continue;

            auto freePlace = std::find(m_Controllers.begin(), m_Controllers.end(), nullptr);
            if (freePlace == m_Controllers.end())
                freePlace = m_Controllers.insert(freePlace, nullptr);

            *freePlace = controller->retain();
        }
    }
}
