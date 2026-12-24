#include "InputSettings.h"

#include <Actions/ActionInput.h>
#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    Str( AxisSide );

    static constexpr char s_NotAButton[] = " has a press point, but can't be a button";
    static constexpr char s_WrongPress[] = ": its press point needs LetGoBelow above 0, and PressedFrom from there up to 1";

    static InputSettings s_Current;

    bool PressPoint::IsPressed(float amount, bool wasPressed) const {
        return amount >= (wasPressed ? LetGoBelow : PressedFrom);
    }

    bool PressPoint::IsValid() const {
        return LetGoBelow > 0.0f && LetGoBelow <= PressedFrom && PressedFrom <= 1.0f;
    }

    PressPoint InputSettings::GetPressPoint(const InputCode& input) const {
        auto found = PressPoints.find(input);
        return found == PressPoints.end() ? PressPoint() : found->second;
    }

    std::vector<std::string> InputSettings::FindProblems() const {
        std::vector<std::string> problems;

        for (const auto& [input, point] : PressPoints) {
            if (!ActionInput(input).Fits(ActionKind::Button))
                problems.push_back(input.GetName() + s_NotAButton);
            if (!point.IsValid())
                problems.push_back(input.GetName() + s_WrongPress);
        }

        if (!AxisSide.IsValid())
            problems.push_back(std::string(Str::AxisSide) + s_WrongPress);

        return problems;
    }

    bool InputSettings::Use(const InputSettings& settings) {
        std::vector<std::string> problems = settings.FindProblems();
        for (const std::string& problem : problems)
            LOG_ERR("[Input] These settings aren't used. %s\n", problem.c_str());

        if (problems.empty())
            s_Current = settings;

        return problems.empty();
    }

    const InputSettings& InputSettings::GetCurrent() {
        return s_Current;
    }
}
