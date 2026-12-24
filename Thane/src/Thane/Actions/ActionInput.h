#pragma once

#include <vector>

#include <Events/InputCodes.h>
#include <Utils/EnumNames.h>

namespace Thane {
    enum class ActionKind { Button, Axis, Axis2D };

    inline const EnumNames<ActionKind> ActionKindNames = {
        THN_NAME(ActionKind, Button), THN_NAME(ActionKind, Axis), THN_NAME(ActionKind, Axis2D)
    };

    struct ActionInput {
        ActionInput(const InputCode& input) : Codes({ input }) {}
        ActionInput(KeyCode key) : Codes({ key }) {}
        ActionInput(MouseCode button) : Codes({ button }) {}
        ActionInput(GamepadCode button) : Codes({ button }) {}

        static ActionInput Axis(const InputCode& negative, const InputCode& positive);
        static ActionInput Axis2D(const InputCode& up, const InputCode& down, const InputCode& left, const InputCode& right);

        bool IsSingle() const { return Codes.size() == 1; }
        bool IsPair() const { return Codes.size() == 2; }
        bool IsFourWay() const { return Codes.size() == 4; }

        bool Fits(ActionKind kind) const;

        std::vector<InputCode> Codes;

    private:
        explicit ActionInput(const std::vector<InputCode>& codes) : Codes(codes) {}
    };
}
