#pragma once

#include "ActionInput.h"

namespace Thane {
    enum class ActionRule { Press, Hold, Tap, DoubleTap, Repeat, Toggle };

    struct ActionWhen {
        static ActionWhen Hold(float seconds) { return { ActionRule::Hold, seconds }; }
        static ActionWhen Tap(float seconds) { return { ActionRule::Tap, seconds }; }
        static ActionWhen DoubleTap(float seconds) { return { ActionRule::DoubleTap, seconds }; }
        static ActionWhen Repeat(float seconds) { return { ActionRule::Repeat, seconds }; }
        static ActionWhen Toggle() { return { ActionRule::Toggle }; }

        bool CountsAtOnce() const { return Rule == ActionRule::Press || Rule == ActionRule::Repeat || Rule == ActionRule::Toggle; }
        bool FitsKind(ActionKind kind) const { return kind == ActionKind::Button || Rule == ActionRule::Press || Rule == ActionRule::Repeat; }

        bool NeedsTime() const { return Rule != ActionRule::Press && Rule != ActionRule::Toggle; }
        bool HasNeededTime() const { return !NeedsTime() || Seconds > 0.0f; }

        ActionRule Rule = ActionRule::Press;
        float Seconds = 0.0f;
    };
}
