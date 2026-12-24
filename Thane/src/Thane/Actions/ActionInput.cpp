#include "ActionInput.h"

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

    bool ActionInput::Fits(ActionKind kind) const {
        const InputCode& input = Codes.front();

        switch (kind) {
            case ActionKind::Button:
                return IsSingle() && !IsStick(input) && !(input == MouseCode::Wheel);

            case ActionKind::Axis:
                return IsPair() || (IsSingle() && (input == MouseCode::Wheel || IsTrigger(input)));

            case ActionKind::Axis2D:
                return IsFourWay() || (IsSingle() && IsStick(input));
        }

        return false;
    }
}
