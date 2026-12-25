#include "SurfaceDrawing.h"

#include <algorithm>

namespace Thane {
    static constexpr float s_Gap       = 2.0f;
    static constexpr float s_Rounding  = 5.0f;
    static constexpr float s_LabelSize = 17.0f;

    static const EnumNames<KeyCode> s_PrintedOnKeys = {
        { KeyCode::GraveAccent, "`" }, { KeyCode::Minus, "-" }, { KeyCode::Equal, "=" }, { KeyCode::LeftBracket, "[" }, { KeyCode::RightBracket, "]" }, { KeyCode::Backslash, "\\" },
        { KeyCode::Semicolon, ";" }, { KeyCode::Apostrophe, "'" }, { KeyCode::Comma, "," }, { KeyCode::Period, "." }, { KeyCode::Slash, "/" }, { KeyCode::Escape, "Esc" }
    };

    ImU32 GetOutcomeColor(StepOutcome outcome) {
        switch (outcome) {
            case StepOutcome::Worked:  return TestColors::Worked;
            case StepOutcome::Odd:     return TestColors::Odd;
            case StepOutcome::Failed:  return TestColors::Failed;
            case StepOutcome::Missing: return TestColors::Missing;
            default:                   return TestColors::Shape;
        }
    }

    static int GetWeight(StepOutcome outcome) {
        switch (outcome) {
            case StepOutcome::Failed: return 4;
            case StepOutcome::Odd:    return 3;
            case StepOutcome::Worked: return 2;
            default:                  return outcome == StepOutcome::Missing ? 1 : 0;
        }
    }

    static StepOutcome FindWorstOutcome(const InputTest& test, const ControlSurface& surface, const InputCode& input) {
        StepOutcome worst = StepOutcome::Waiting;
        for (const StepResult& result : test.GetReport().GetResults()) {
            bool isAbout = result.Surface == surface.Name && std::find(result.Wanted.begin(), result.Wanted.end(), input) != result.Wanted.end();
            if (isAbout && GetWeight(result.Outcome) > GetWeight(worst))
                worst = result.Outcome;
        }

        return worst;
    }

    static void DrawShape(ImDrawList* draw, const SurfaceControl& control, ImVec2 from, ImVec2 to, ImU32 color, float outline) {
        ImVec2 center((from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f);
        float radius = (to.x - from.x) * 0.5f;

        if (control.IsRound && outline > 0.0f)
            draw->AddCircle(center, radius, color, 0, outline);
        else if (control.IsRound)
            draw->AddCircleFilled(center, radius, color);
        else if (outline > 0.0f)
            draw->AddRect(from, to, color, s_Rounding, 0, outline);
        else
            draw->AddRectFilled(from, to, color, s_Rounding);
    }

    static void DrawLabel(ImDrawList* draw, const SurfaceControl& control, ImVec2 from, ImVec2 to) {
        std::string label = control.Label;
        if (control.Input.Device == InputCode::DeviceKind::Keyboard) {
            auto printed = s_PrintedOnKeys.find((KeyCode)control.Input.Code);
            if (printed != s_PrintedOnKeys.end())
                label = printed->second;
        }

        size_t space = label.find(' ');
        if (space != std::string::npos && label.size() > 5)
            label[space] = '\n';

        ImFont* font = ImGui::GetFont();
        ImVec2 atFullSize = font->CalcTextSizeA(s_LabelSize, FLT_MAX, 0.0f, label.c_str());

        float scale = std::min((to.x - from.x - 6.0f) / atFullSize.x, 1.0f);
        ImVec2 position((from.x + to.x - atFullSize.x * scale) * 0.5f, (from.y + to.y - atFullSize.y * scale) * 0.5f);
        draw->AddText(font, s_LabelSize * scale, position, TestColors::Label, label.c_str());
    }

    static void DrawAmount(ImDrawList* draw, const SurfaceControl& control, Vec2f amount, ImVec2 from, ImVec2 to) {
        bool isStick = control.Input == GamepadCode::LeftStick || control.Input == GamepadCode::RightStick || control.Input == GamepadCode::DPad;
        bool isTrigger = control.Input == GamepadCode::LeftTrigger || control.Input == GamepadCode::RightTrigger;

        if (amount.Magnitude() == 0.0f)
            return;

        if (isStick) {
            float radius = (to.x - from.x) * 0.5f;
            draw->AddCircleFilled(ImVec2(from.x + radius * (1.0f + amount.X), from.y + radius * (1.0f - amount.Y)), 9.0f, TestColors::Pressed);
        } else if (isTrigger) {
            draw->AddRectFilled(ImVec2(from.x, to.y - (to.y - from.y) * amount.X), to, TestColors::Pressed, s_Rounding);
        } else {
            DrawShape(draw, control, from, to, TestColors::Pressed, 0.0f);
        }
    }

    void DrawSurface(const InputTest& test, const ControlSurface& surface, ImVec2 corner, ImVec2 size) {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        float unit = std::min(size.x / surface.Width, size.y / surface.Height);
        ImVec2 start(corner.x + (size.x - surface.Width * unit) * 0.5f, corner.y);

        const InputStep* step = test.GetStep();
        auto isWanted = [&](const InputCode& input) { return step && std::find(step->Wanted.begin(), step->Wanted.end(), input) != step->Wanted.end(); };

        std::vector<SurfaceControl> largestFirst = surface.Controls;
        std::stable_sort(largestFirst.begin(), largestFirst.end(), [](const SurfaceControl& a, const SurfaceControl& b) { return a.Width * a.Height > b.Width * b.Height; });

        for (const SurfaceControl& control : largestFirst) {
            ImVec2 from(start.x + control.X * unit + s_Gap, start.y + control.Y * unit + s_Gap);
            ImVec2 to(from.x + control.Width * unit - s_Gap * 2.0f, from.y + control.Height * unit - s_Gap * 2.0f);

            DrawShape(draw, control, from, to, GetOutcomeColor(FindWorstOutcome(test, surface, control.Input)), 0.0f);
            DrawAmount(draw, control, test.GetWatcher().GetInput(control.Input).Amount, from, to);
            DrawShape(draw, control, from, to, isWanted(control.Input) ? TestColors::Wanted : TestColors::Quiet, isWanted(control.Input) ? 4.0f : 1.0f);

            bool isStickWithButton = control.Input == GamepadCode::LeftStick || control.Input == GamepadCode::RightStick;
            if (!isStickWithButton)
                DrawLabel(draw, control, from, to);
        }
    }
}
