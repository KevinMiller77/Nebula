#include "InputWatcher.h"

#include <cmath>
#include <iterator>
#include <utility>

#include <Core/InputSettings.h>
#include <Events/Events.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>

namespace Thane {
    static constexpr size_t s_MostLines = 60;

    InputWatcher::InputWatcher() {
        m_OnAction = Events::Listen<ActionEvent>([this](const ActionEvent& event) { AddMoment(event); });
        m_OnLoss = Events::Listen<DeviceLost>([this](const DeviceLost& loss) { m_Loss = loss; });
    }

    void InputWatcher::Watch(const SurfaceUse& use) {
        m_Watched = use;
        m_Inputs.clear();
        Forget();
    }

    // What is still held stays, so that a fast player can press the next key before letting go of this one.
    void InputWatcher::Forget() {
        for (auto input = m_Inputs.begin(); input != m_Inputs.end();) {
            if (input->second.IsPressed) {
                input->second.Presses = 0;
                input->second.WasHeldBefore = true;
                input->second.ShortestPause = -1.0f;
                input++;
                continue;
            }

            m_Actions.erase(input->first.GetName());
            input = m_Inputs.erase(input);
        }

        for (auto action = m_Actions.begin(); action != m_Actions.end();) {
            bool isCanceled = !action->second.Moments.empty() && action->second.Moments.back() == ActionMoment::Canceled;
            action = !isCanceled && GetInput(InputCode::FromName(action->first)).IsPressed ? std::next(action) : m_Actions.erase(action);
        }

        m_OtherGamepads.clear();
        m_Loss.reset();
        m_MouseTravel = { 0.0f, 0.0f };
    }

    HeardInput InputWatcher::GetInput(const InputCode& input) const {
        auto heard = m_Inputs.find(input);
        return heard == m_Inputs.end() ? HeardInput() : heard->second;
    }

    HeardAction InputWatcher::GetAction(const std::string& name) const {
        auto heard = m_Actions.find(name);
        return heard == m_Actions.end() ? HeardAction() : heard->second;
    }

    std::optional<SurfaceUse> InputWatcher::TakeUse() {
        return std::exchange(m_LastUse, std::nullopt);
    }

    void InputWatcher::OnEvent(Event& event) {
        static const SurfaceUse s_Keyboard = { &ControlSurface::Find(InputCode::DeviceKind::Keyboard) };
        static const SurfaceUse s_Mouse = { &ControlSurface::Find(InputCode::DeviceKind::Mouse) };

        switch (event.GetEventType()) {
            case EventType::KeyPressed:
                if (auto& press = static_cast<KeyPressedEvent&>(event); press.GetRepeatCount() == 0)
                    Move(s_Keyboard, (KeyCode)press.GetKeyCode(), { 1.0f, 0.0f });
                break;
            case EventType::KeyReleased:
                Move(s_Keyboard, (KeyCode)static_cast<KeyReleasedEvent&>(event).GetKeyCode(), { 0.0f, 0.0f });
                break;

            case EventType::MouseButtonPressed:
                Move(s_Mouse, static_cast<MouseButtonPressedEvent&>(event).GetButton(), { 1.0f, 0.0f });
                break;
            case EventType::MouseButtonReleased:
                Move(s_Mouse, static_cast<MouseButtonReleasedEvent&>(event).GetButton(), { 0.0f, 0.0f });
                break;
            case EventType::MouseScrolled:
                if (float amount = static_cast<MouseScrolledEvent&>(event).GetYOffset(); amount != 0.0f) {
                    MouseCode direction = amount > 0.0f ? MouseCode::WheelUp : MouseCode::WheelDown;
                    Move(s_Mouse, direction, { std::abs(amount), 0.0f });
                    Move(s_Mouse, direction, { 0.0f, 0.0f });
                }
                break;
            case EventType::MouseMoved:
                MoveMouse(static_cast<MouseMovedEvent&>(event).getPos());
                break;

            case EventType::GamepadFound: {
                auto& found = static_cast<GamepadFoundEvent&>(event);
                m_Gamepads[found.GetGamepad()] = found.GetKind();
                AddLine(false, "Gamepad " + std::to_string(found.GetGamepad()) + " found, " + GamepadKindNames.at(found.GetKind()));
                break;
            }
            case EventType::GamepadLost: {
                int gamepad = static_cast<GamepadLostEvent&>(event).GetGamepad();
                m_Gamepads.erase(gamepad);
                AddLine(false, "Gamepad " + std::to_string(gamepad) + " lost");
                break;
            }
            case EventType::GamepadInput: {
                auto& input = static_cast<GamepadInputEvent&>(event);
                auto known = m_Gamepads.find(input.GetGamepad());
                GamepadKind kind = known != m_Gamepads.end() ? known->second : m_Watched.Surface ? m_Watched.Surface->Kind : GamepadKind::Xbox;
                Move({ &ControlSurface::Find(InputCode::DeviceKind::Gamepad, kind), input.GetGamepad() }, input.GetInput(), input.GetValue());
                break;
            }

            case EventType::WindowLostFocus:
            case EventType::WindowFocus:
                m_HasFocus = event.GetEventType() == EventType::WindowFocus;
                m_MousePosition.reset();
                AddLine(false, m_HasFocus ? "This window is in front" : "Another app is in front");
                break;
            default:
                break;
        }
    }

    void InputWatcher::Move(const SurfaceUse& use, const InputCode& input, Vec2f amount) {
        PressPoint point = InputSettings::GetCurrent().GetPressPoint(input);
        bool isWatched = !m_Watched.Surface || (use.Surface == m_Watched.Surface && use.Gamepad == m_Watched.Gamepad);
        if (!isWatched) {
            if (point.IsPressed(amount.Magnitude(), false)) {
                m_LastUse = use;
                if (use.Surface->IsGamepad())
                    m_OtherGamepads.insert(use.Gamepad);
            }
            return;
        }

        HeardInput& heard = m_Inputs[input];
        heard.Amount = amount;
        if (amount.Magnitude() > heard.Furthest.Magnitude())
            heard.Furthest = amount;

        bool isWheel = input == MouseCode::WheelUp || input == MouseCode::WheelDown;
        bool isPressed = isWheel ? amount.X > 0.0f : point.IsPressed(amount.Magnitude(), heard.IsPressed);
        bool wasPressed = std::exchange(heard.IsPressed, isPressed);
        if (isPressed == wasPressed)
            return;

        if (isPressed) {
            float pause = heard.LetGoAt < 0.0f ? -1.0f : m_Clock - heard.LetGoAt;
            if (pause >= 0.0f && (heard.ShortestPause < 0.0f || pause < heard.ShortestPause))
                heard.ShortestPause = pause;

            heard.Furthest = amount;
            heard.PressedAt = m_Clock;
            heard.Presses++;
            m_LastUse = use;
        } else {
            heard.LetGoAt = m_Clock;
        }

        if (!isWheel || isPressed)
            AddLine(false, input.GetName() + (isWheel ? " turned" : isPressed ? " down" : " up"));
    }

    void InputWatcher::MoveMouse(Vec2f to) {
        Vec2f from = std::exchange(m_MousePosition, to).value_or(to);
        m_MouseTravel += Vec2f(to.X - from.X, from.Y - to.Y);
    }

    void InputWatcher::AddMoment(const ActionEvent& event) {
        HeardAction& heard = m_Actions[event.Name];
        heard.LastAt = m_Clock;
        if (event.Moment == ActionMoment::Started || Vec2f::Magnitude(event.Axis2D) > heard.Furthest.Magnitude())
            heard.Furthest = event.Axis2D;

        if (event.Moment == ActionMoment::Ongoing) {
            heard.OngoingCount++;
            heard.Total += event.Axis2D;
            return;
        }

        heard.Moments.push_back(event.Moment);
        if (!(InputCode::FromName(event.Name) == MouseCode::Move))
            AddLine(true, event.Name + " " + ActionMomentNames.at(event.Moment));
    }

    void InputWatcher::AddLine(bool isAction, const std::string& text) {
        m_Lines.push_back({ isAction, text });
        if (m_Lines.size() > s_MostLines)
            m_Lines.erase(m_Lines.begin());
    }
}
