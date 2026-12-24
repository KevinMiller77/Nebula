#include "ActionInput.h"

#include <algorithm>

namespace Thane {
    ActionInput ActionInput::Axis(const InputCode& negative, const InputCode& positive) {
        return ActionInput(std::vector<InputCode> { negative, positive });
    }

    ActionInput ActionInput::Axis2D(const InputCode& up, const InputCode& down, const InputCode& left, const InputCode& right) {
        return ActionInput(std::vector<InputCode> { up, down, left, right });
    }

    static bool IsStick(const InputCode& input) {
        return input == GamepadCode::LeftStick || input == GamepadCode::RightStick || input == GamepadCode::DPad;
    }

    static bool IsTrigger(const InputCode& input) {
        return input == GamepadCode::LeftTrigger || input == GamepadCode::RightTrigger;
    }

    static bool IsStickSide(const InputCode& input) {
        return input == GamepadCode::LeftStickX || input == GamepadCode::LeftStickY || input == GamepadCode::RightStickX || input == GamepadCode::RightStickY;
    }

    static bool IsButton(const InputCode& input) {
        return !IsStick(input) && !IsStickSide(input) && !(input == MouseCode::Wheel) && !(input == MouseCode::Move);
    }

    bool ActionInput::Fits(ActionKind kind) const {
        const InputCode& input = Codes.front();
        bool areButtons = std::all_of(Codes.begin(), Codes.end(), IsButton);

        switch (kind) {
            case ActionKind::Button:
                return IsSingle() && areButtons;

            case ActionKind::Axis:
                return (IsPair() && areButtons) || (IsSingle() && (input == MouseCode::Wheel || IsTrigger(input) || IsStickSide(input)));

            case ActionKind::Axis2D:
                return (IsFourWay() && areButtons) || (IsSingle() && (IsStick(input) || input == MouseCode::Move));
        }

        return false;
    }
}
