#pragma once

#include <functional>

#include <Actions/Actions.h>
#include <Core/InputSettings.h>
#include <Events/GamepadEvent.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>
#include <Events/WindowEvent.h>

class PlayedInput {
public:
    PlayedInput(const std::function<void(Thane::Event&)>& onEvent, const std::function<void(float)>& onUpdate) : m_OnEvent(onEvent), m_OnUpdate(onUpdate) {
        Thane::Actions::Reset();
        Thane::InputSettings::Use({});
    }

    ~PlayedInput() { Thane::Actions::Reset(); }

    template<typename T>
    void Send(T event) {
        m_OnEvent(event);
        Thane::Actions::OnEvent(event);
    }

    void Wait(float seconds) {
        constexpr float frame = 1.0f / 60.0f;
        for (float passed = 0.0f; passed < seconds; passed += frame) {
            Thane::Actions::Update(frame);
            m_OnUpdate(frame);
        }
    }

    void HoldKey(Thane::KeyCode key) { Send(Thane::KeyPressedEvent((int)key, 0)); Wait(0.03f); }
    void LetGoOfKey(Thane::KeyCode key) { Send(Thane::KeyReleasedEvent((int)key)); Wait(0.03f); }

    void PressKey(Thane::KeyCode key, float seconds = 0.05f) {
        HoldKey(key);
        Wait(seconds);
        LetGoOfKey(key);
    }

    void MoveGamepad(Thane::GamepadCode input, Thane::Vec2f amount, int gamepad = 0) {
        Send(Thane::GamepadInputEvent(gamepad, input, amount));
        Wait(0.03f);
    }

    void PressGamepad(Thane::GamepadCode input, float seconds = 0.05f) {
        MoveGamepad(input, { 1.0f, 0.0f });
        Wait(seconds);
        MoveGamepad(input, { 0.0f, 0.0f });
    }

private:
    std::function<void(Thane::Event&)> m_OnEvent;
    std::function<void(float)> m_OnUpdate;
};
