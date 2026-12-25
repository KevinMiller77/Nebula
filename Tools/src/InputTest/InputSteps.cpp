#include "InputSteps.h"

#include <algorithm>

#include <Utils/EnumNames.h>

namespace Thane {
    static const std::vector<ActionMoment> s_WholePress = { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped };

    std::string InputSteps::DescribeMoments(const std::vector<ActionMoment>& moments) {
        std::string text;
        for (ActionMoment moment : moments)
            text += (text.empty() ? "" : ", ") + ActionMomentNames.at(moment);

        return text.empty() ? "nothing" : text;
    }

    // A trigger is a button and also an amount from 0 to 1, and an action is only one of them
    std::string InputSteps::GetAmountAction(const InputCode& trigger) {
        return trigger.GetName() + "Amount";
    }

    // Blocks nothing, so the actions of the controls go on below it
    Ref<ActionSet> InputSteps::MakeSet(const Action& action) {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetCodeName(action.Name);
        set->SetBlocks(ActionBlocks::Nothing);
        set->Add(action);

        return set;
    }

    // Every input has an action with the name of the input, so both can be compared
    Ref<ActionSet> InputSteps::MakeControlActions(const ControlSurface& surface) {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetCodeName(surface.Name);
        set->SetBlocks(ActionBlocks::Nothing);

        for (const std::string& name : InputCode::GetAllNames()) {
            InputCode input = InputCode::FromName(name);
            if (input.Device != surface.Device)
                continue;

            for (ActionKind kind : { ActionKind::Button, ActionKind::Axis2D, ActionKind::Axis }) {
                if (!ActionInput(input).Fits(kind))
                    continue;

                set->Add({ name, kind, { input } });
                break;
            }
        }

        if (surface.IsGamepad()) {
            for (GamepadCode trigger : { GamepadCode::LeftTrigger, GamepadCode::RightTrigger })
                set->Add({ GetAmountAction(trigger), ActionKind::Axis, { trigger } });
        }

        return set;
    }

    bool InputSteps::AreWholePresses(const std::vector<ActionMoment>& moments) {
        for (size_t i = 0; i < moments.size(); i++) {
            if (moments[i] != s_WholePress[i % s_WholePress.size()])
                return false;
        }

        return !moments.empty() && moments.size() % s_WholePress.size() == 0;
    }

    // The moments since the last start, so that a player can try again
    std::vector<ActionMoment> InputSteps::GetLastStory(const HeardAction& action) {
        auto start = std::find(action.Moments.rbegin(), action.Moments.rend(), ActionMoment::Started);
        return start == action.Moments.rend() ? std::vector<ActionMoment>() : std::vector<ActionMoment>(start.base() - 1, action.Moments.end());
    }
}
