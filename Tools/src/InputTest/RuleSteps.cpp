#include "InputSteps.h"

#include <algorithm>
#include <cmath>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include "FormatText.h"

namespace Thane {
    static constexpr float s_HoldTime    = 0.5f;
    static constexpr float s_TapTime     = 0.25f;
    static constexpr float s_SecondPress = 0.4f;
    static constexpr float s_RepeatDelay = 0.5f;
    static constexpr float s_RepeatEvery = 0.25f;
    static constexpr float s_Leeway      = 0.1f;

    Str( Actions );

    Str( Hold      );
    Str( Tap       );
    Str( DoubleTap );
    Str( Repeat    );
    Str( Toggle    );

    using Moments = std::vector<ActionMoment>;

    static const Moments s_Counted = { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped };
    static const Moments s_CalledOff = { ActionMoment::Started, ActionMoment::Canceled };

    struct RuleTest {
        std::string Name;
        Moments Expected;

        float ShortestPress = 0.0f;
        float LongestPress = 100.0f;
    };

    // A press of the wrong length may be tried again. One of the right length has to give the expected moments
    static StepOutcome CheckRule(StepState& step, const InputCode& button, const RuleTest& rule) {
        HeardInput heard = step.Heard.GetInput(button);
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(rule.Name));

        step.Status = "The action heard: " + InputSteps::DescribeMoments(story);
        if (heard.Presses == 0 || heard.IsPressed || step.Heard.GetClock() - heard.LetGoAt < s_Leeway)
            return StepOutcome::Waiting;

        float length = heard.GetPressLength();
        bool isRightLength = length > rule.ShortestPress && length < rule.LongestPress;
        if (story == rule.Expected && isRightLength)
            return StepOutcome::Worked;

        step.Status += FormatText(". You held it for %.2f seconds. ", length) + (length > rule.LongestPress ? "Shorter, please" : "Once more, please");
        if (!isRightLength || step.Heard.GetClock() - heard.LetGoAt < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        step.Notes.push_back(FormatText("Held for %.2f seconds, the action heard: ", length) + InputSteps::DescribeMoments(story) + ", not " + InputSteps::DescribeMoments(rule.Expected));
        return StepOutcome::Failed;
    }

    static InputStep MakeRule(const std::string& title, const InputCode& button, const ActionWhen& when, const RuleTest& rule) {
        return { Str::Actions, title, "Tests the rule " + rule.Name + ".", { button }, [=](StepState& step) { return CheckRule(step, button, rule); }, InputSteps::MakeSet({ rule.Name, { button }, when }) };
    }

    static StepOutcome CheckDoubleTap(StepState& step) {
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(Str::DoubleTap));
        step.Status = "The action heard: " + InputSteps::DescribeMoments(story);

        return story == s_Counted ? StepOutcome::Worked : StepOutcome::Waiting;
    }

    static StepOutcome CheckRepeat(StepState& step, const InputCode& button) {
        HeardInput heard = step.Heard.GetInput(button);
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(Str::Repeat));
        int count = (int)std::count(story.begin(), story.end(), ActionMoment::Triggered);
        step.Status = FormatText("It counted %d times", count);

        bool hasEnded = !story.empty() && story.back() == ActionMoment::Stopped;
        if (!hasEnded || count < 3)
            return StepOutcome::Waiting;

        float expected = 2.0f + std::floor((heard.GetPressLength() - s_RepeatDelay) / s_RepeatEvery);
        if (std::abs(count - expected) <= 1.0f)
            return StepOutcome::Worked;

        step.Notes.push_back(FormatText("Held for %.2f seconds, it counted %d times, not %.0f", heard.GetPressLength(), count, expected));
        return StepOutcome::Failed;
    }

    static StepOutcome CheckToggle(StepState& step, const InputCode& button) {
        HeardInput heard = step.Heard.GetInput(button);
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(Str::Toggle));
        step.Status = Actions::IsHeld(Str::Toggle) ? "It is on. Press once more" : "It is off";

        bool isSettled = !heard.IsPressed && step.Heard.GetClock() - heard.LetGoAt > s_Leeway;
        if (heard.Presses < 2 || !isSettled)
            return StepOutcome::Waiting;
        if (story == s_Counted)
            return StepOutcome::Worked;

        step.Notes.push_back("After two presses, the action heard: " + InputSteps::DescribeMoments(story));
        return StepOutcome::Failed;
    }

    void InputSteps::AddRules(const InputCode& button, const std::string& label, std::vector<InputStep>& steps) {
        steps.push_back(MakeRule("HOLD " + label + " for a second, then let go", button, ActionWhen::Hold(s_HoldTime), { Str::Hold, s_Counted, s_HoldTime + s_Leeway }));
        steps.push_back(MakeRule("Tap " + label + ", very short", button, ActionWhen::Hold(s_HoldTime), { Str::Hold, s_CalledOff, 0.0f, s_HoldTime - s_Leeway }));
        steps.back().Help = "Too short for the rule Hold, so the action must be canceled.";

        steps.push_back(MakeRule("Tap " + label + " once more, very short", button, ActionWhen::Tap(s_TapTime), { Str::Tap, s_Counted, 0.0f, s_TapTime - s_Leeway * 0.5f }));
        steps.push_back(MakeRule("HOLD " + label + " for a second again", button, ActionWhen::Tap(s_TapTime), { Str::Tap, s_CalledOff, s_TapTime + s_Leeway }));
        steps.back().Help = "Too long for the rule Tap, so the action must be canceled.";

        steps.push_back({ Str::Actions, "Press " + label + " twice, fast", "Tests the rule DoubleTap.", { button }, CheckDoubleTap, InputSteps::MakeSet({ Str::DoubleTap, { button }, ActionWhen::DoubleTap(s_SecondPress) }) });
        steps.push_back({ Str::Actions, "HOLD " + label + " until it counted 5 times, then let go", "Tests the rule Repeat.", { button },
                          [=](StepState& step) { return CheckRepeat(step, button); }, InputSteps::MakeSet({ Str::Repeat, { button }, ActionWhen::Repeat(s_RepeatDelay, s_RepeatEvery) }) });
        steps.push_back({ Str::Actions, "Press " + label + ", and then once more", "Tests the rule Toggle: on, then off.", { button },
                          [=](StepState& step) { return CheckToggle(step, button); }, InputSteps::MakeSet({ Str::Toggle, { button }, ActionWhen::Toggle() }) });
    }
}
