#include "InputSteps.h"

#include <algorithm>
#include <cmath>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include "FormatText.h"

namespace Thane {
    static constexpr float s_DragLength = 150.0f;

    LogStr( AnotherApp, "Another app" );

    Str( Together   );
    Str( Connection );

    Str( Walk );
    Str( Lean );

    using Moments = std::vector<ActionMoment>;

    static const SurfaceControl& GetMainButton(const ControlSurface& surface) {
        if (surface.IsGamepad())
            return *surface.FindControl(GamepadCode::South);

        return surface.Device == InputCode::DeviceKind::Mouse ? *surface.FindControl(MouseCode::ButtonLeft) : *surface.FindControl(KeyCode::Space);
    }

    static StepOutcome CheckWalkAndPress(StepState& step, const std::vector<InputCode>& held, const InputCode& button, Vec2f expected, float& heldFor) {
        Vec2f walk = Actions::GetAxis2D(Str::Walk);
        bool isPressed = Actions::IsHeld(button.GetName());

        bool isDeviceReady = std::all_of(held.begin(), held.end(), [&](const InputCode& input) { return step.Heard.GetInput(input).Amount.Magnitude() > 0.9f; });
        bool isRight = isPressed && (walk - expected).Magnitude() < 0.35f;
        heldFor = isDeviceReady ? heldFor + step.FrameTime : 0.0f;

        std::string missing;
        for (const InputCode& input : held)
            missing += step.Heard.GetInput(input).Amount.Magnitude() > 0.9f ? "" : " " + input.GetName();

        step.Status = missing.empty() ? "All of them are heard" : "Not heard:" + missing;
        if (isDeviceReady && isRight)
            return StepOutcome::Worked;
        if (heldFor < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        step.Notes.push_back(FormatText("Walk got %.2f sideways and %.2f up, and the button is %s", walk.X, walk.Y, isPressed ? "held" : "not held"));
        return StepOutcome::Failed;
    }

    static InputStep MakeWalkAndPress(const ControlSurface& surface) {
        const SurfaceControl& main = GetMainButton(surface);
        std::vector<InputCode> held = { main.Input };
        ActionInput keys = ActionInput::Axis2D(KeyCode::W, KeyCode::S, KeyCode::A, KeyCode::D);
        Vec2f expected = { 1.0f, 0.0f };

        if (surface.IsGamepad()) {
            held.push_back(GamepadCode::LeftStick);
        } else {
            held.insert(held.end(), { KeyCode::W, KeyCode::D });
            expected = { std::sqrt(0.5f), std::sqrt(0.5f) };
        }

        std::string title = surface.IsGamepad() ? "Hold " + main.Label + " and push the LEFT STICK right" : "Hold W, D and " + main.Label + " together";
        return { Str::Together, title, "Like walking and jumping.", held, [=, heldFor = 0.0f](StepState& step) mutable { return CheckWalkAndPress(step, held, main.Input, expected, heldFor); },
                 InputSteps::MakeSet({ Str::Walk, ActionKind::Axis2D, { surface.IsGamepad() ? ActionInput(GamepadCode::LeftStick) : keys } }) };
    }

    static InputStep MakeLean(const SurfaceControl& negative, const SurfaceControl& positive) {
        auto check = [=, lowest = 0.0f, highest = 0.0f](StepState& step) mutable {
            float now = Actions::GetAxis(Str::Lean);
            lowest = std::min(lowest, now);
            highest = std::max(highest, now);
            step.Status = FormatText("From %.2f to %.2f, now %.2f", lowest, highest, now);

            return lowest < -0.9f && highest > 0.9f && now == 0.0f ? StepOutcome::Worked : StepOutcome::Waiting;
        };

        return { Str::Together, "Press " + negative.Label + " all the way. Let go. Then " + positive.Label, "The two sides of one action, from -1 to 1.", { negative.Input, positive.Input }, check,
                 InputSteps::MakeSet({ Str::Lean, ActionKind::Axis, { ActionInput::Axis(negative.Input, positive.Input) } }) };
    }

    static InputStep MakeDrag() {
        return { Str::Together, "Hold the left button and move the mouse", "Like dragging a window. Then let go.", { MouseCode::ButtonLeft, MouseCode::Move }, [length = 0.0f, last = Vec2f(0.0f, 0.0f)](StepState& step) mutable {
            Vec2f travel = step.Heard.GetMouseTravel();
            if (Actions::IsHeld(InputCode(MouseCode::ButtonLeft).GetName()))
                length += (travel - last).Magnitude();

            last = travel;
            step.Status = FormatText("Dragged %.0f of %.0f", length, s_DragLength);

            return length > s_DragLength && !step.Heard.GetInput(MouseCode::ButtonLeft).IsPressed ? StepOutcome::Worked : StepOutcome::Waiting;
        } };
    }

    static StepOutcome CheckLeavingWhileHeld(StepState& step, const InputCode& button) {
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(button.GetName()));
        step.Status = "The action heard: " + InputSteps::DescribeMoments(story);
        if (step.Heard.HasFocus() || story.empty() || (story.back() != ActionMoment::Canceled && step.Heard.GetClock() - step.Heard.GetAction(button.GetName()).LastAt < InputSteps::AnswerTime))
            return StepOutcome::Waiting;
        if (story.back() == ActionMoment::Canceled)
            return StepOutcome::Worked;

        step.Notes.push_back("The window is gone, but the action heard: " + InputSteps::DescribeMoments(story));
        return StepOutcome::Failed;
    }

    static StepOutcome CheckPressesElsewhere(StepState& step, const InputCode& button, int& pressesThere) {
        HeardInput heard = step.Heard.GetInput(button);
        Moments moments = step.Heard.GetAction(button.GetName()).Moments;
        if (!step.Heard.HasFocus())
            pressesThere = heard.Presses;

        step.Status = FormatText("The gamepad sent %d presses there. The actions heard: ", pressesThere) + InputSteps::DescribeMoments(moments);
        if (!moments.empty() && pressesThere > 0 && !step.Heard.HasFocus()) {
            step.Notes.push_back("The game heard a press that was meant for another app");
            return StepOutcome::Failed;
        }

        return step.Heard.HasFocus() && pressesThere > 0 && !heard.IsPressed ? StepOutcome::Worked : StepOutcome::Waiting;
    }

    static void AddAnotherApp(const ControlSurface& surface, std::vector<InputStep>& steps) {
        const SurfaceControl& main = GetMainButton(surface);
        const SurfaceControl& held = surface.IsGamepad() ? main : *surface.FindControl(KeyCode::LeftShift);

        steps.push_back({ LogStr::AnotherApp, "Hold " + held.Label + ", and click on another app", "The game must let go of it.", { held.Input },
                          [button = held.Input](StepState& step) { return CheckLeavingWhileHeld(step, button); } });
        steps.back().AllowsOthers = true;

        if (surface.IsGamepad()) {
            steps.push_back({ LogStr::AnotherApp, "Stay there, and press " + main.Label + " twice. Then click back here", "The game must not hear it.", { main.Input },
                              [button = main.Input, pressesThere = 0](StepState& step) mutable { return CheckPressesElsewhere(step, button, pressesThere); } });
            steps.back().AllowsOthers = true;
        }

        InputStep back = InputSteps::MakePress(main);
        back.Group = LogStr::AnotherApp;
        back.Title = "Click back here, and press " + main.Label;
        back.AllowsOthers = true;
        steps.push_back(back);
    }

    static StepOutcome CheckLoss(StepState& step) {
        InputCode stick = GamepadCode::LeftStick;
        Moments story = InputSteps::GetLastStory(step.Heard.GetAction(stick.GetName()));
        bool isGone = step.Heard.GetGamepads().count(step.Tested.Gamepad) == 0;
        step.Status = "The stick's action heard: " + InputSteps::DescribeMoments(story);
        if (!isGone)
            return StepOutcome::Waiting;

        std::optional<DeviceLost> loss = step.Heard.GetLoss();
        if (!loss)
            return StepOutcome::Waiting;

        bool wasHeld = !story.empty() && story.back() != ActionMoment::Stopped;
        if (!wasHeld)
            step.Notes.push_back("The stick was let go before the gamepad was gone, so canceling wasn't tested");
        else if (story.back() != ActionMoment::Canceled)
            step.Notes.push_back("The gamepad is gone, but the stick's action heard: " + InputSteps::DescribeMoments(story));
        if (!loss->WasInUse)
            step.Notes.push_back("DeviceLost says the gamepad wasn't in use");

        return step.Notes.empty() || !wasHeld ? StepOutcome::Worked : StepOutcome::Failed;
    }

    static StepOutcome CheckReturn(StepState& step) {
        for (auto [gamepad, kind] : step.Heard.GetGamepads()) {
            if (kind != step.Tested.Surface->Kind) {
                step.Status = "Another kind of gamepad is connected: " + GamepadKindNames.at(kind);
                continue;
            }

            if (gamepad != step.Tested.Gamepad)
                step.Notes.push_back(FormatText("It was gamepad %d, and now it is %d", step.Tested.Gamepad, gamepad));

            step.Tested.Gamepad = gamepad;
            return StepOutcome::Worked;
        }

        return StepOutcome::Waiting;
    }

    static void AddConnection(const ControlSurface& surface, std::vector<InputStep>& steps) {
        steps.push_back({ Str::Connection, "Hold the LEFT STICK up. Then pull the cable, or switch the gamepad off", "Keep the stick up until this moves on.", { GamepadCode::LeftStick }, CheckLoss });
        steps.back().LosesGamepad = true;

        steps.push_back({ Str::Connection, "Connect it again", "Wait until its light is steady.", {}, CheckReturn });
        steps.back().LosesGamepad = true;

        steps.push_back(InputSteps::MakePress(GetMainButton(surface)));
        steps.back().Group = Str::Connection;
    }

    std::vector<InputStep> InputSteps::MakeAll(const ControlSurface& surface) {
        const SurfaceControl& main = GetMainButton(surface);
        std::vector<InputStep> steps;

        if (surface.IsGamepad())
            steps.push_back(MakeRest("Put it down for a moment. Don't touch it"));

        AddControlSteps(surface, steps);
        if (surface.IsGamepad())
            steps.push_back(MakeRest("Put it down once more, after the sticks moved"));

        AddRules(main.Input, main.Label, steps);

        if (surface.Device == InputCode::DeviceKind::Mouse) {
            steps.push_back(MakeDrag());
            return steps;
        }

        steps.push_back(MakeWalkAndPress(surface));
        if (surface.IsGamepad())
            steps.push_back(MakeLean(*surface.FindControl(GamepadCode::LeftTrigger), *surface.FindControl(GamepadCode::RightTrigger)));
        else
            steps.push_back(MakeLean(*surface.FindControl(KeyCode::Q), *surface.FindControl(KeyCode::E)));

        AddAnotherApp(surface, steps);
        if (surface.IsGamepad())
            AddConnection(surface, steps);

        return steps;
    }
}
