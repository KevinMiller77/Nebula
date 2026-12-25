#include "InputSteps.h"

#include <algorithm>
#include <cmath>

#include <Actions/Actions.h>
#include "FormatText.h"

namespace Thane {
    static constexpr float s_ShakingPause = 0.04f;
    static constexpr float s_WheelRest    = 0.3f;
    static constexpr float s_MouseTravel  = 150.0f;

    static const std::vector<ActionMoment> s_WholePress = { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped };

    static bool IsStick(const InputCode& input) {
        return input == GamepadCode::LeftStick || input == GamepadCode::RightStick || input == GamepadCode::DPad;
    }

    static bool IsTrigger(const InputCode& input) {
        return input == GamepadCode::LeftTrigger || input == GamepadCode::RightTrigger;
    }

    static bool IsWheel(const InputCode& input) {
        return input == MouseCode::WheelUp || input == MouseCode::WheelDown;
    }

    static bool IsDeviceInUse(const ControlSurface& surface) {
        bool isGamepad = Actions::GetDevice() == InputDevice::Gamepad;
        return isGamepad == surface.IsGamepad() && (!isGamepad || Actions::GetGamepadKind() == surface.Kind);
    }

    static StepOutcome CheckPress(StepState& step, const InputCode& input) {
        HeardInput heard = step.Heard.GetInput(input);
        HeardAction action = step.Heard.GetAction(input.GetName());
        if (!heard.WasPressed())
            return StepOutcome::Waiting;

        float sinceLetGo = step.Heard.GetClock() - heard.LetGoAt;
        if (heard.IsPressed || (IsWheel(input) && (action.Moments.empty() || sinceLetGo < s_WheelRest))) {
            step.Status = heard.IsPressed ? "Now let go" : "Heard. A bit more, then stop";
            return StepOutcome::Waiting;
        }

        bool isWhole = InputSteps::AreWholePresses(action.Moments);
        if (!isWhole && sinceLetGo < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        if (!isWhole) {
            step.Notes.push_back("The action heard: " + InputSteps::DescribeMoments(action.Moments) + ", not " + InputSteps::DescribeMoments(s_WholePress));
            return StepOutcome::Failed;
        }

        if (!IsDeviceInUse(*step.Tested.Surface)) {
            step.Notes.push_back("Actions::GetDevice still names another device");
            return StepOutcome::Failed;
        }

        if (!IsWheel(input) && heard.ShortestPause >= 0.0f && heard.ShortestPause < s_ShakingPause)
            step.Notes.push_back(FormatText("It came twice within %.0f ms. The contact may shake", heard.ShortestPause * 1000.0f));

        return StepOutcome::Worked;
    }

    InputStep InputSteps::MakePress(const SurfaceControl& control) {
        InputCode input = control.Input;
        InputStep step { control.Group, "Press " + control.Label, "Once, then let go.", { input }, [=](StepState& state) { return CheckPress(state, input); } };

        if (input == KeyCode::CapsLock)
            step.Help = "On a Mac it counts as held until the second press, so press it twice.";
        if (input == KeyCode::Alt)
            step.Help = "Thane has one name for both Alt keys, so it can't tell them apart.";
        if (IsWheel(input))
            step.Title = input == MouseCode::WheelUp ? "Scroll UP, as if to the top of a page" : "Scroll DOWN, as if to the end of a page";
        if (IsWheel(input))
            step.Help = "A few notches, then stop.";

        return step;
    }

    static StepOutcome CheckMouseMove(StepState& step, Vec2f direction, float& waited) {
        Vec2f travel = step.Heard.GetMouseTravel();
        step.Status = FormatText("%.0f sideways, %.0f up", travel.X, travel.Y);
        if (travel.Dot(direction) < s_MouseTravel)
            return StepOutcome::Waiting;

        Vec2f heard = step.Heard.GetAction(InputCode(MouseCode::Move).GetName()).Total;
        if (heard.Dot(direction) > s_MouseTravel * 0.5f)
            return StepOutcome::Worked;

        waited += step.FrameTime;
        if (waited < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        step.Notes.push_back(FormatText("The mouse moved, but the action got %.2f sideways and %.2f up", heard.X, heard.Y));
        return StepOutcome::Failed;
    }

    static void AddMouseMoves(const SurfaceControl& control, std::vector<InputStep>& steps) {
        for (auto [name, direction] : { std::pair("RIGHT", Vec2f(1.0f, 0.0f)), std::pair("LEFT", Vec2f(-1.0f, 0.0f)), std::pair("UP", Vec2f(0.0f, 1.0f)), std::pair("DOWN", Vec2f(0.0f, -1.0f)) }) {
            steps.push_back({ control.Group, std::string("Move the mouse ") + name, "Without a button.", { control.Input },
                              [direction = direction, waited = 0.0f](StepState& step) mutable { return CheckMouseMove(step, direction, waited); } });
        }
    }

    void InputSteps::AddControlSteps(const ControlSurface& surface, std::vector<InputStep>& steps) {
        std::vector<std::string> groups;
        for (const SurfaceControl& control : surface.Controls) {
            if (std::find(groups.begin(), groups.end(), control.Group) == groups.end())
                groups.push_back(control.Group);
        }

        for (const std::string& group : groups) {
            for (const SurfaceControl& control : surface.Controls) {
                if (control.Group != group)
                    continue;

                bool hasAmounts = IsTrigger(control.Input) && surface.Kind != GamepadKind::Switch;
                if (control.Input == MouseCode::Move)
                    AddMouseMoves(control, steps);
                else if (IsStick(control.Input))
                    AddStickSteps(control, steps);
                else
                    steps.push_back(hasAmounts ? MakeTrigger(control) : MakePress(control));
            }
        }
    }
}
