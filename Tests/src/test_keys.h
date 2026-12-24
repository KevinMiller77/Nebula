#pragma once

#include <Actions/ActionInput.h>

namespace TestKeys {
    using Thane::ActionInput;
    using Thane::KeyCode;

    inline const ActionInput WASD   = ActionInput::Axis2D(KeyCode::W, KeyCode::S, KeyCode::A, KeyCode::D);
    inline const ActionInput IJKL   = ActionInput::Axis2D(KeyCode::I, KeyCode::K, KeyCode::J, KeyCode::L);
    inline const ActionInput Arrows = ActionInput::Axis2D(KeyCode::Up, KeyCode::Down, KeyCode::Left, KeyCode::Right);
}
