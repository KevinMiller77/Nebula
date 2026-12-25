#include "MacGamepads.h"

#include <algorithm>
#include <string>
#include <utility>

#include <GameController/GameController.hpp>

namespace Thane {
    static constexpr char s_PlayStationName[] = "Dual";
    static constexpr char s_SwitchName[]      = "Switch";

    // Apple's names are DualSense, DualShock 4, Switch Pro Controller, Nintendo Switch Joy-Con (L/R) and Xbox One
    static GamepadKind FindKind(const GC::Controller* controller) {
        std::string name = controller->productCategory()->utf8String();
        if (name.find(s_PlayStationName) != std::string::npos)
            return GamepadKind::PlayStation;

        return name.find(s_SwitchName) != std::string::npos ? GamepadKind::Switch : GamepadKind::Xbox;
    }

    static std::map<GamepadCode, GC::ButtonInput*> FindButtons(const GC::ExtendedGamepad* gamepad) {
        std::map<GamepadCode, GC::ButtonInput*> buttons = {
            { GamepadCode::South, gamepad->buttonA() }, { GamepadCode::East, gamepad->buttonB() },
            { GamepadCode::West, gamepad->buttonX() }, { GamepadCode::North, gamepad->buttonY() },
            { GamepadCode::LeftShoulder, gamepad->leftShoulder() }, { GamepadCode::RightShoulder, gamepad->rightShoulder() },
            { GamepadCode::LeftTrigger, gamepad->leftTrigger() }, { GamepadCode::RightTrigger, gamepad->rightTrigger() },
            { GamepadCode::Start, gamepad->buttonMenu() }, { GamepadCode::Select, gamepad->buttonOptions() },
            { GamepadCode::LeftStickPress, gamepad->leftThumbstickButton() }, { GamepadCode::RightStickPress, gamepad->rightThumbstickButton() },
            { GamepadCode::TouchpadPress, gamepad->buttons()->object<GC::ButtonInput>(GCInputDualShockTouchpadButton) }
        };

        for (auto button = buttons.begin(); button != buttons.end();)
            button = button->second ? std::next(button) : buttons.erase(button);

        return buttons;
    }

    static Vec2f ReadDirectionPad(const GC::DirectionPad* pad) {
        return { pad->xAxis()->value(), pad->yAxis()->value() };
    }

    static GamepadTracker::Amounts ReadSticks(const GC::ExtendedGamepad* gamepad) {
        return {
            { GamepadCode::LeftStick, ReadDirectionPad(gamepad->leftThumbstick()) },
            { GamepadCode::RightStick, ReadDirectionPad(gamepad->rightThumbstick()) }
        };
    }

    static GamepadTracker::Amounts ReadButtons(const GC::ExtendedGamepad* gamepad) {
        GamepadTracker::Amounts amounts = { { GamepadCode::DPad, ReadDirectionPad(gamepad->dpad()) } };
        for (const auto& [input, button] : FindButtons(gamepad))
            amounts[input] = { button->value(), 0.0f };

        return amounts;
    }

    // Apple tells of a diagonal in two calls, first X and then Y. Those become one change.
    static void CollectDirections(GC::DirectionPad* pad, Ref<std::vector<GamepadTracker::Amounts>> changes) {
        __block Vec2f last = ReadDirectionPad(pad);
        __block bool hasOnlyMovedX = false;

        pad->setValueChangedHandler(^(GC::DirectionPad*, float x, float y) {
            bool isSecondCall = hasOnlyMovedX && x == last.X && !changes->empty() && changes->back().count(GamepadCode::DPad);
            if (isSecondCall)
                changes->pop_back();

            changes->push_back({ { GamepadCode::DPad, { x, y } } });
            hasOnlyMovedX = !isSecondCall && y == last.Y;
            last = { x, y };
        });
    }

    static void StartCollecting(const GC::ExtendedGamepad* gamepad, Ref<std::vector<GamepadTracker::Amounts>> changes) {
        for (const auto& [input, button] : FindButtons(gamepad)) {
            GamepadCode code = input;
            button->setValueChangedHandler(^(GC::ButtonInput*, float amount, bool) {
                changes->push_back({ { code, { amount, 0.0f } } });
            });
        }

        CollectDirections(gamepad->dpad(), changes);
    }

    static void StopCollecting(const GC::ExtendedGamepad* gamepad) {
        for (const auto& [input, button] : FindButtons(gamepad))
            button->setValueChangedHandler(nullptr);

        gamepad->dpad()->setValueChangedHandler(nullptr);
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

    MacGamepads::MacGamepads() {
        GC::Controller::setShouldMonitorBackgroundEvents(true);
    }

    MacGamepads::~MacGamepads() {
        for (Gamepad& gamepad : m_Gamepads) {
            if (gamepad.Controller)
                ReleaseController(gamepad);
        }
    }

    void MacGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        std::vector<GC::Controller*> pluggedIn = FindPluggedIn();
        RemoveUnplugged(pluggedIn, send);
        AddNew(pluggedIn);

        for (size_t i = 0; i < m_Gamepads.size(); i++) {
            const Gamepad& gamepad = m_Gamepads[i];
            if (!gamepad.Controller)
                continue;

            m_Tracker.SendIfNew((int)i, gamepad.Kind, send);
            m_Tracker.SendChanges((int)i, ReadSticks(gamepad.Controller->extendedGamepad()), send);

            for (const GamepadTracker::Amounts& change : std::exchange(*gamepad.ButtonChanges, {}))
                m_Tracker.SendChanges((int)i, change, send);
        }
    }

    void MacGamepads::RemoveUnplugged(const std::vector<GC::Controller*>& pluggedIn, const GamepadTracker::EventCallbackFn& send) {
        for (size_t i = 0; i < m_Gamepads.size(); i++) {
            Gamepad& gamepad = m_Gamepads[i];
            if (!gamepad.Controller || std::find(pluggedIn.begin(), pluggedIn.end(), gamepad.Controller) != pluggedIn.end())
                continue;

            ReleaseController(gamepad);
            m_Tracker.SendLost((int)i, send);
        }
    }

    void MacGamepads::AddNew(const std::vector<GC::Controller*>& pluggedIn) {
        for (GC::Controller* controller : pluggedIn) {
            if (FindPlace(controller) != m_Gamepads.end())
                continue;

            auto freePlace = FindPlace(nullptr);
            if (freePlace == m_Gamepads.end())
                freePlace = m_Gamepads.insert(freePlace, Gamepad());

            freePlace->Controller = controller->retain();
            freePlace->Kind = FindKind(controller);
            freePlace->ButtonChanges = CreateRef<std::vector<GamepadTracker::Amounts>>();
            freePlace->ButtonChanges->push_back(ReadButtons(controller->extendedGamepad()));
            StartCollecting(controller->extendedGamepad(), freePlace->ButtonChanges);
        }
    }

    std::vector<MacGamepads::Gamepad>::iterator MacGamepads::FindPlace(const GC::Controller* controller) {
        return std::find_if(m_Gamepads.begin(), m_Gamepads.end(), [&](const Gamepad& gamepad) { return gamepad.Controller == controller; });
    }

    void MacGamepads::ReleaseController(Gamepad& gamepad) {
        StopCollecting(gamepad.Controller->extendedGamepad());
        gamepad.Controller->release();
        gamepad = {};
    }
}
