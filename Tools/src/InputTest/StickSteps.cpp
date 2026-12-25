#include "InputSteps.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <Core/InputSettings.h>
#include "FormatText.h"

namespace Thane {
    static constexpr float s_TimeToPutDown = 1.5f;
    static constexpr float s_RestTime      = 3.0f;

    static constexpr size_t s_CirclePlaces = 16;

    static std::string GetSideName(const InputCode& stick, Vec2f direction) {
        if (stick == GamepadCode::DPad)
            return InputCode(direction.Y > 0.0f ? GamepadCode::DPadUp : direction.Y < 0.0f ? GamepadCode::DPadDown : direction.X < 0.0f ? GamepadCode::DPadLeft : GamepadCode::DPadRight).GetName();

        return stick.GetName() + (direction.X != 0.0f ? "X" : "Y");
    }

    static StepOutcome CheckDirection(StepState& step, const InputCode& stick, Vec2f direction, float& restedFor) {
        HeardInput heard = step.Heard.GetInput(stick);
        float along = heard.Furthest.Dot(direction);
        float across = std::abs(heard.Furthest.X * direction.Y - heard.Furthest.Y * direction.X);
        step.Status = FormatText("%.2f sideways, %.2f up", heard.Amount.X, heard.Amount.Y);

        restedFor = heard.Amount.Magnitude() < DeadZone().MovesFrom ? restedFor + step.FrameTime : 0.0f;
        if (along < 0.8f || across > 0.5f || restedFor <= 0.0f)
            return StepOutcome::Waiting;

        std::string sideName = GetSideName(stick, direction);
        HeardAction whole = step.Heard.GetAction(stick.GetName());
        HeardAction side = step.Heard.GetAction(sideName);

        bool isSideRight = stick == GamepadCode::DPad ? InputSteps::AreWholePresses(side.Moments) : side.Furthest.X * (direction.X + direction.Y) > 0.8f;
        bool isRight = isSideRight && whole.Furthest.Dot(direction) > 0.8f;
        if (!isRight && restedFor < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        if (!isRight) {
            step.Notes.push_back(FormatText("The device sent %.2f, but the action %s got %.2f and %s got %.2f", along, stick.GetName().c_str(), whole.Furthest.Dot(direction), sideName.c_str(), side.Furthest.X));
            return StepOutcome::Failed;
        }

        if (along < DeadZone().FullFrom)
            step.Notes.push_back(FormatText("It only reached %.2f. A game gets full speed from %.2f", along, DeadZone().FullFrom));

        return StepOutcome::Worked;
    }

    static void AddDirections(const SurfaceControl& control, std::vector<InputStep>& steps) {
        for (auto [name, direction] : { std::pair("UP", Vec2f(0.0f, 1.0f)), std::pair("RIGHT", Vec2f(1.0f, 0.0f)), std::pair("DOWN", Vec2f(0.0f, -1.0f)), std::pair("LEFT", Vec2f(-1.0f, 0.0f)) }) {
            steps.push_back({ control.Group, "Push the " + control.Label + " " + name, "All the way, then let go.", { control.Input },
                              [input = control.Input, direction = direction, restedFor = 0.0f](StepState& step) mutable { return CheckDirection(step, input, direction, restedFor); } });
        }
    }

    static InputStep MakeCircle(const SurfaceControl& control) {
        std::array<float, s_CirclePlaces> furthest = {};
        return { control.Group, "Roll the " + control.Label + " around its edge", "Slowly, one full turn. Then let go.", { control.Input }, [input = control.Input, furthest](StepState& step) mutable {
            Vec2f now = step.Heard.GetInput(input).Amount;
            size_t place = (size_t)((std::atan2(now.Y, now.X) / (2.0f * MATH_PI) + 0.5f) * s_CirclePlaces) % s_CirclePlaces;
            furthest[place] = std::max(furthest[place], now.Magnitude());

            size_t reached = std::count_if(furthest.begin(), furthest.end(), [](float amount) { return amount > 0.8f; });
            step.Status = FormatText("%zu of %zu places reached", reached, s_CirclePlaces);
            if (reached < s_CirclePlaces || now.Magnitude() > DeadZone().MovesFrom)
                return StepOutcome::Waiting;

            float weakest = *std::min_element(furthest.begin(), furthest.end());
            if (weakest < DeadZone().FullFrom)
                step.Notes.push_back(FormatText("On one side it only reached %.2f. A game gets full speed from %.2f", weakest, DeadZone().FullFrom));

            return StepOutcome::Worked;
        } };
    }

    // A stick rests near zero. A game sees it move by itself when that is more than its dead zone
    InputStep InputSteps::MakeRest(const std::string& title) {
        return { "Sticks", title, "This finds sticks that don't rest in the middle.", {}, [furthest = 0.0f](StepState& step) mutable {
            for (GamepadCode stick : { GamepadCode::LeftStick, GamepadCode::RightStick }) {
                if (step.Time > s_TimeToPutDown)
                    furthest = std::max(furthest, step.Heard.GetInput(stick).Amount.Magnitude());
            }

            step.Status = FormatText("%.0f seconds left, furthest %.3f", std::max(s_TimeToPutDown + s_RestTime - step.Time, 0.0f), furthest);
            if (step.Time < s_TimeToPutDown + s_RestTime)
                return StepOutcome::Waiting;

            if (furthest > DeadZone().RestsUpTo)
                step.Notes.push_back(FormatText("A stick rests at %.3f. Up to %.2f is normal", furthest, DeadZone().RestsUpTo));

            return furthest > DeadZone().MovesFrom ? StepOutcome::Failed : StepOutcome::Worked;
        } };
    }

    static StepOutcome CheckTrigger(StepState& step, const InputCode& input, float& heldHalfFor, bool& wasHalf) {
        HeardInput heard = step.Heard.GetInput(input);
        float now = heard.Amount.X;

        heldHalfFor = now > 0.25f && now < 0.75f ? heldHalfFor + step.FrameTime : 0.0f;
        wasHalf |= heldHalfFor > 0.5f;
        bool wasFull = wasHalf && heard.Furthest.X > 0.9f;

        step.Status = FormatText("%.2f: ", now) + (!wasHalf ? "hold it half way" : !wasFull ? "good, now all the way" : "good, now let go");
        if (!wasFull || now > 0.0f)
            return StepOutcome::Waiting;

        float heardByAction = step.Heard.GetAction(InputSteps::GetAmountAction(input)).Furthest.X;
        bool isPressHeard = InputSteps::AreWholePresses(step.Heard.GetAction(input.GetName()).Moments);
        if ((heardByAction < 0.9f || !isPressHeard) && step.Heard.GetClock() - heard.LetGoAt < InputSteps::AnswerTime)
            return StepOutcome::Waiting;

        if (heardByAction < 0.9f)
            step.Notes.push_back(FormatText("The trigger sent %.2f, but the action got %.2f", heard.Furthest.X, heardByAction));
        if (!isPressHeard)
            step.Notes.push_back("As a button, the action heard: " + InputSteps::DescribeMoments(step.Heard.GetAction(input.GetName()).Moments));
        if (!step.Notes.empty())
            return StepOutcome::Failed;

        if (heard.Furthest.X < 0.98f)
            step.Notes.push_back(FormatText("It only reached %.2f", heard.Furthest.X));

        return StepOutcome::Worked;
    }

    InputStep InputSteps::MakeTrigger(const SurfaceControl& control) {
        return { control.Group, "Press " + control.Label + " HALF WAY and hold it", "Then all the way. Then let go.", { control.Input },
                 [input = control.Input, heldHalfFor = 0.0f, wasHalf = false](StepState& step) mutable { return CheckTrigger(step, input, heldHalfFor, wasHalf); } };
    }

    void InputSteps::AddStickSteps(const SurfaceControl& control, std::vector<InputStep>& steps) {
        AddDirections(control, steps);
        if (!(control.Input == GamepadCode::DPad))
            steps.push_back(MakeCircle(control));
    }
}
