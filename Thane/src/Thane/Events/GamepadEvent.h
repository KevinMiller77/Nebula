#pragma once

#include "Event.h"

namespace Thane {
    class GamepadInputEvent : public Event {
    public:
        GamepadInputEvent(int gamepad, GamepadCode input, Vec2f value) : m_Gamepad(gamepad), m_Input(input), m_Value(value) {}

        int GetGamepad() const { return m_Gamepad; }
        GamepadCode GetInput() const { return m_Input; }
        Vec2f GetValue() const { return m_Value; }

        EVENT_CLASS_TYPE(GamepadInput)
        EVENT_CLASS_CATEGORY(EventCategoryGamepad | EventCategoryInput)

    private:
        int m_Gamepad;
        GamepadCode m_Input;
        Vec2f m_Value;
    };

    class GamepadLostEvent : public Event {
    public:
        explicit GamepadLostEvent(int gamepad) : m_Gamepad(gamepad) {}

        int GetGamepad() const { return m_Gamepad; }

        EVENT_CLASS_TYPE(GamepadLost)
        EVENT_CLASS_CATEGORY(EventCategoryGamepad | EventCategoryInput)

    private:
        int m_Gamepad;
    };
}
