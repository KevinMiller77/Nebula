#pragma once

#include <map>
#include <string>
#include <vector>

#include <Events/InputCodes.h>

namespace Thane {
    struct PressPoint {
        float PressedFrom = 0.5f;
        float LetGoBelow = 0.4f;

        bool IsPressed(float amount, bool wasPressed) const;
        bool IsValid() const;
    };

    struct InputSettings {
        std::map<InputCode, PressPoint> PressPoints;
        PressPoint AxisSide;

        PressPoint GetPressPoint(const InputCode& input) const;

        std::vector<std::string> FindProblems() const;

        static bool Use(const InputSettings& settings);
        static const InputSettings& GetCurrent();
    };
}
