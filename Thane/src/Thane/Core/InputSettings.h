#pragma once

#include <map>
#include <string>
#include <vector>

#include <Events/InputCodes.h>
#include <Math/Math.h>
#include <Utils/GUID.h>

namespace Thane {
    struct DeadZone {
        float RestsUpTo = 0.1f;
        float MovesFrom = 0.15f;
        float FullFrom = 0.925f;

        Vec2f RemoveFrom(Vec2f value, bool wasMoving) const;
        bool IsValid() const;
    };

    struct PressPoint {
        float PressedFrom = 0.5f;
        float LetGoBelow = 0.4f;

        bool IsPressed(float amount, bool wasPressed) const;
        bool IsValid() const;
    };

    struct InputSettings {
        std::map<InputCode, DeadZone> DeadZones;
        std::map<InputCode, PressPoint> PressPoints;
        PressPoint AxisSide;

        bool GamepadWithoutFocus = false;

        GUID KeyboardPrompts;
        std::map<GamepadKind, GUID> GamepadPrompts;

        DeadZone GetDeadZone(const InputCode& input) const;
        PressPoint GetPressPoint(const InputCode& input) const;
        GUID GetPrompts(InputCode::DeviceKind device, GamepadKind gamepad) const;

        std::vector<std::string> FindProblems() const;

        static bool Use(const InputSettings& settings);
        static const InputSettings& GetCurrent();
    };
}
