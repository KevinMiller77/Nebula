#pragma once

#include <functional>
#include <string>
#include <vector>

#include <Actions/ActionSet.h>
#include <Core/Ref.h>
#include "InputWatcher.h"

namespace Thane {
    enum class StepOutcome { Waiting, Worked, Odd, Failed, Missing };

    struct StepState {
        const InputWatcher& Heard;
        SurfaceUse Tested;

        float Time = 0.0f;
        float FrameTime = 0.0f;

        std::string Status;
        std::vector<std::string> Notes;
    };

    struct InputStep {
        std::string Group;
        std::string Title;
        std::string Help;

        std::vector<InputCode> Wanted;
        std::function<StepOutcome(StepState&)> Check;

        Ref<ActionSet> Set = nullptr;
        bool AllowsOthers = false;
        bool LosesGamepad = false;
    };

    namespace InputSteps {
        inline constexpr float AnswerTime = 0.5f;

        Ref<ActionSet> MakeControlActions(const ControlSurface& surface);
        std::vector<InputStep> MakeAll(const ControlSurface& surface);

        void AddControlSteps(const ControlSurface& surface, std::vector<InputStep>& steps);

        void AddStickSteps(const SurfaceControl& control, std::vector<InputStep>& steps);

        InputStep MakePress(const SurfaceControl& control);
        InputStep MakeTrigger(const SurfaceControl& control);
        InputStep MakeRest(const std::string& title);

        void AddRules(const InputCode& button, const std::string& label, std::vector<InputStep>& steps);

        Ref<ActionSet> MakeSet(const Action& action);
        std::vector<ActionMoment> GetLastStory(const HeardAction& action);

        bool AreWholePresses(const std::vector<ActionMoment>& moments);
        std::string GetAmountAction(const InputCode& trigger);
        std::string DescribeMoments(const std::vector<ActionMoment>& moments);
    }
}
