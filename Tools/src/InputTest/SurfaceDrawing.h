#pragma once

#include <imgui.h>

#include "InputTest.h"

namespace Thane {
    namespace TestColors {
        constexpr ImU32 Quiet   = IM_COL32(150, 150, 155, 255);
        constexpr ImU32 Shape   = IM_COL32(48, 48, 54, 255);
        constexpr ImU32 Label   = IM_COL32(235, 235, 240, 255);

        constexpr ImU32 Wanted  = IM_COL32(178, 120, 255, 255);
        constexpr ImU32 Pressed = IM_COL32(110, 190, 255, 255);

        constexpr ImU32 Worked  = IM_COL32(70, 140, 90, 255);
        constexpr ImU32 Odd     = IM_COL32(190, 145, 50, 255);
        constexpr ImU32 Failed  = IM_COL32(200, 75, 70, 255);
        constexpr ImU32 Missing = IM_COL32(32, 32, 36, 255);
    }

    ImU32 GetOutcomeColor(StepOutcome outcome);

    void DrawSurface(const InputTest& test, const ControlSurface& surface, ImVec2 corner, ImVec2 size);
}
