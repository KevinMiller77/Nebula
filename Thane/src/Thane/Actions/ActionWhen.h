#pragma once

#include "ActionInput.h"

namespace Thane {
    enum class ActionRule { Press, Hold, Tap, DoubleTap, Repeat };

    struct ActionWhen {
        static ActionWhen Hold(float seconds) { return { ActionRule::Hold, seconds }; }
        static ActionWhen Tap(float seconds) { return { ActionRule::Tap, seconds }; }
        static ActionWhen DoubleTap(float seconds) { return { ActionRule::DoubleTap, seconds }; }
        static ActionWhen Repeat(float seconds) { return { ActionRule::Repeat, seconds }; }

        bool CountsAtOnce() const { return Rule == ActionRule::Press || Rule == ActionRule::Repeat; }
        bool FitsKind(ActionKind kind) const { return CountsAtOnce() || kind == ActionKind::Button; }
        bool HasNeededTime() const { return Rule == ActionRule::Press || Seconds > 0.0f; }

        ActionRule Rule = ActionRule::Press;
        float Seconds = 0.0f;
    };
}
