#pragma once

#include "ActionInput.h"

namespace Thane {
    enum class ActionRule { Press, Hold, Tap, DoubleTap };

    struct ActionWhen {
        static ActionWhen Hold(float seconds) { return { ActionRule::Hold, seconds }; }
        static ActionWhen Tap(float seconds) { return { ActionRule::Tap, seconds }; }
        static ActionWhen DoubleTap(float seconds) { return { ActionRule::DoubleTap, seconds }; }

        bool FitsKind(ActionKind kind) const { return Rule == ActionRule::Press || kind == ActionKind::Button; }
        bool HasNeededTime() const { return Rule == ActionRule::Press || Seconds > 0.0f; }

        ActionRule Rule = ActionRule::Press;
        float Seconds = 0.0f;
    };
}
