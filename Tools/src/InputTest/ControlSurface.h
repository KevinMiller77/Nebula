#pragma once

#include <string>
#include <vector>

#include <Events/InputCodes.h>

namespace Thane {
    struct SurfaceControl {
        InputCode Input;
        std::string Label;
        std::string Group;

        float X = 0.0f;
        float Y = 0.0f;
        float Width = 1.0f;
        float Height = 1.0f;

        bool IsRound = false;
    };

    struct ControlSurface {
        static const std::vector<ControlSurface>& GetAll();
        static const ControlSurface& Find(InputCode::DeviceKind device, GamepadKind kind = GamepadKind::Xbox);

        const SurfaceControl* FindControl(const InputCode& input) const;
        bool IsGamepad() const { return Device == InputCode::DeviceKind::Gamepad; }

        std::string Name;
        InputCode::DeviceKind Device;
        GamepadKind Kind;

        std::vector<SurfaceControl> Controls;
        std::vector<std::string> NotRead;

        float Width = 0.0f;
        float Height = 0.0f;
    };
}
