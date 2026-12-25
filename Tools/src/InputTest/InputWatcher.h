#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <Actions/ActionEvent.h>
#include <Actions/DeviceEvent.h>
#include <Events/Event.h>
#include <Events/Listener.h>
#include "ControlSurface.h"

namespace Thane {
    inline const EnumNames<ActionMoment> ActionMomentNames = {
        THN_NAME(ActionMoment, Started), THN_NAME(ActionMoment, Ongoing), THN_NAME(ActionMoment, Triggered),
        THN_NAME(ActionMoment, Stopped), THN_NAME(ActionMoment, Canceled)
    };

    struct SurfaceUse {
        const ControlSurface* Surface = nullptr;
        int Gamepad = 0;
    };

    struct HeardInput {
        Vec2f Amount = { 0.0f, 0.0f };
        Vec2f Furthest = { 0.0f, 0.0f };

        bool IsPressed = false;
        bool WasHeldBefore = false;
        int Presses = 0;

        float PressedAt = -1.0f;
        float LetGoAt = -1.0f;
        float ShortestPause = -1.0f;

        bool WasPressed() const { return Presses > 0 || WasHeldBefore; }
        float GetPressLength() const { return IsPressed || LetGoAt < 0.0f ? 0.0f : LetGoAt - PressedAt; }
    };

    struct HeardAction {
        std::vector<ActionMoment> Moments;
        int OngoingCount = 0;

        Vec2f Furthest = { 0.0f, 0.0f };
        Vec2f Total = { 0.0f, 0.0f };
        float LastAt = 0.0f;
    };

    struct HeardLine {
        bool IsAction = false;
        std::string Text;
    };

    class InputWatcher {
    public:
        InputWatcher();

        void Watch(const SurfaceUse& use);
        void Forget();

        void AddTime(float ts) { m_Clock += ts; }
        void OnEvent(Event& event);

        HeardInput GetInput(const InputCode& input) const;
        HeardAction GetAction(const std::string& name) const;
        const std::map<InputCode, HeardInput>& GetInputs() const { return m_Inputs; }

        Vec2f GetMouseTravel() const { return m_MouseTravel; }
        float GetClock() const { return m_Clock; }
        bool HasFocus() const { return m_HasFocus; }

        const std::map<int, GamepadKind>& GetGamepads() const { return m_Gamepads; }
        const std::set<int>& GetOtherGamepads() const { return m_OtherGamepads; }
        const std::optional<DeviceLost>& GetLoss() const { return m_Loss; }

        std::optional<SurfaceUse> TakeUse();
        const std::vector<HeardLine>& GetLines() const { return m_Lines; }

    private:
        void Move(const SurfaceUse& use, const InputCode& input, Vec2f amount);
        void MoveMouse(Vec2f to);
        void AddMoment(const ActionEvent& event);
        void AddLine(bool isAction, const std::string& text);

        SurfaceUse m_Watched;
        std::optional<SurfaceUse> m_LastUse;

        std::map<InputCode, HeardInput> m_Inputs;
        std::map<std::string, HeardAction> m_Actions;
        std::vector<HeardLine> m_Lines;

        std::map<int, GamepadKind> m_Gamepads;
        std::set<int> m_OtherGamepads;
        std::optional<DeviceLost> m_Loss;

        std::optional<Vec2f> m_MousePosition;
        Vec2f m_MouseTravel = { 0.0f, 0.0f };

        float m_Clock = 0.0f;
        bool m_HasFocus = true;

        Listener m_OnAction;
        Listener m_OnLoss;
    };
}
