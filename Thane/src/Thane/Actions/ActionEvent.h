#pragma once

#include <string>

#include <Math/Math.h>

namespace Thane {
    enum class ActionMoment { Started, Ongoing, Triggered, Stopped, Canceled };

    struct ActionEvent {
        std::string Name;
        ActionMoment Moment;

        Vec2f Axis2D;
        float Axis;

        float HeldTime;
        float Progress;

        bool Is(const std::string& name) const { return Name == name; }
    };
}
