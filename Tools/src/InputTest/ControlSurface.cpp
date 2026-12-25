#include "ControlSurface.h"

#include <algorithm>
#include <map>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Prompts/InputPrompts.h>

namespace Thane {
    LogStr( MainKeys,     "Main keys" );
    LogStr( FunctionKeys, "Function keys" );
    LogStr( ArrowKeys,    "Arrow keys" );
    LogStr( EditingKeys,  "Editing keys" );
    LogStr( NumberPad,    "Number pad" );
    LogStr( RareKeys,     "Rare keys" );

    Str( Mouse    );
    Str( Buttons  );
    Str( Sticks   );
    Str( Triggers );

    using KeyWidths = std::vector<std::pair<KeyCode, float>>;

    static void AddKeyRow(ControlSurface& keyboard, const std::string& group, float x, float y, const KeyWidths& keys) {
        for (auto [key, width] : keys) {
            keyboard.Controls.push_back({ key, InputPrompts::GetText(key), group, x, y, width });
            x += width;
        }
    }

    static void AddKeyRow(ControlSurface& keyboard, const std::string& group, float x, float y, const std::vector<KeyCode>& keys) {
        KeyWidths widths;
        for (KeyCode key : keys)
            widths.push_back({ key, 1.0f });

        AddKeyRow(keyboard, group, x, y, widths);
    }

    static void AddMainKeys(ControlSurface& keyboard) {
        using K = KeyCode;

        AddKeyRow(keyboard, LogStr::MainKeys, 0.0f, 1.5f, KeyWidths { { K::GraveAccent, 1.0f }, { K::D1, 1.0f }, { K::D2, 1.0f }, { K::D3, 1.0f }, { K::D4, 1.0f },
            { K::D5, 1.0f }, { K::D6, 1.0f }, { K::D7, 1.0f }, { K::D8, 1.0f }, { K::D9, 1.0f }, { K::D0, 1.0f }, { K::Minus, 1.0f }, { K::Equal, 1.0f }, { K::Backspace, 2.0f } });
        AddKeyRow(keyboard, LogStr::MainKeys, 0.0f, 2.5f, KeyWidths { { K::Tab, 1.5f }, { K::Q, 1.0f }, { K::W, 1.0f }, { K::E, 1.0f }, { K::R, 1.0f }, { K::T, 1.0f },
            { K::Y, 1.0f }, { K::U, 1.0f }, { K::I, 1.0f }, { K::O, 1.0f }, { K::P, 1.0f }, { K::LeftBracket, 1.0f }, { K::RightBracket, 1.0f }, { K::Backslash, 1.5f } });
        AddKeyRow(keyboard, LogStr::MainKeys, 0.0f, 3.5f, KeyWidths { { K::CapsLock, 1.75f }, { K::A, 1.0f }, { K::S, 1.0f }, { K::D, 1.0f }, { K::F, 1.0f }, { K::G, 1.0f },
            { K::H, 1.0f }, { K::J, 1.0f }, { K::K, 1.0f }, { K::L, 1.0f }, { K::Semicolon, 1.0f }, { K::Apostrophe, 1.0f }, { K::Enter, 2.25f } });
        AddKeyRow(keyboard, LogStr::MainKeys, 0.0f, 4.5f, KeyWidths { { K::LeftShift, 2.25f }, { K::Z, 1.0f }, { K::X, 1.0f }, { K::C, 1.0f }, { K::V, 1.0f }, { K::B, 1.0f },
            { K::N, 1.0f }, { K::M, 1.0f }, { K::Comma, 1.0f }, { K::Period, 1.0f }, { K::Slash, 1.0f }, { K::RightShift, 2.75f } });
        AddKeyRow(keyboard, LogStr::MainKeys, 0.0f, 5.5f, KeyWidths { { K::LeftControl, 1.5f }, { K::LeftSuper, 1.5f }, { K::Alt, 1.5f }, { K::Space, 6.0f },
            { K::Alt, 1.5f }, { K::RightSuper, 1.5f }, { K::RightControl, 1.5f } });

        bool isLeftAlt = true;
        for (SurfaceControl& control : keyboard.Controls) {
            bool isAlt = control.Input == K::Alt;
            bool isLeft = control.Input == K::LeftSuper || (isAlt && std::exchange(isLeftAlt, false));

            if (isAlt || control.Input == K::LeftSuper || control.Input == K::RightSuper)
                control.Label = (isLeft ? "Left " : "Right ") + control.Label;
        }
    }

    static ControlSurface MakeKeyboard() {
        using K = KeyCode;

        ControlSurface keyboard { "Keyboard", InputCode::DeviceKind::Keyboard, GamepadKind::Xbox };
        keyboard.NotRead = { "Fn", "Volume, brightness and other media keys" };
        keyboard.Width = 22.5f;
        keyboard.Height = 8.0f;

        AddMainKeys(keyboard);

        AddKeyRow(keyboard, LogStr::FunctionKeys, 0.0f, 0.0f, { K::Escape });
        AddKeyRow(keyboard, LogStr::FunctionKeys, 2.0f, 0.0f, { K::F1, K::F2, K::F3, K::F4 });
        AddKeyRow(keyboard, LogStr::FunctionKeys, 6.5f, 0.0f, { K::F5, K::F6, K::F7, K::F8 });
        AddKeyRow(keyboard, LogStr::FunctionKeys, 11.0f, 0.0f, { K::F9, K::F10, K::F11, K::F12 });

        AddKeyRow(keyboard, LogStr::ArrowKeys, 16.25f, 4.5f, { K::Up });
        AddKeyRow(keyboard, LogStr::ArrowKeys, 15.25f, 5.5f, { K::Left, K::Down, K::Right });

        AddKeyRow(keyboard, LogStr::EditingKeys, 15.25f, 1.5f, { K::Insert, K::Home, K::PageUp });
        AddKeyRow(keyboard, LogStr::EditingKeys, 15.25f, 2.5f, { K::Delete, K::End, K::PageDown });

        AddKeyRow(keyboard, LogStr::NumberPad, 18.5f, 1.5f, { K::NumLock, K::KPDivide, K::KPMultiply, K::KPSubtract });
        AddKeyRow(keyboard, LogStr::NumberPad, 18.5f, 2.5f, { K::KP7, K::KP8, K::KP9, K::KPAdd });
        AddKeyRow(keyboard, LogStr::NumberPad, 18.5f, 3.5f, { K::KP4, K::KP5, K::KP6 });
        AddKeyRow(keyboard, LogStr::NumberPad, 18.5f, 4.5f, { K::KP1, K::KP2, K::KP3, K::KPEnter });
        AddKeyRow(keyboard, LogStr::NumberPad, 18.5f, 5.5f, KeyWidths { { K::KP0, 2.0f }, { K::KPDecimal, 1.0f } });

        AddKeyRow(keyboard, LogStr::RareKeys, 15.25f, 0.0f, { K::PrintScreen, K::ScrollLock, K::Pause });
        AddKeyRow(keyboard, LogStr::RareKeys, 0.0f, 7.0f, { K::F13, K::F14, K::F15, K::F16, K::F17, K::F18, K::F19, K::F20, K::F21, K::F22, K::F23, K::F24, K::F25 });
        AddKeyRow(keyboard, LogStr::RareKeys, 13.5f, 7.0f, { K::World1, K::World2 });

        return keyboard;
    }

    static ControlSurface MakeMouse() {
        ControlSurface mouse { Str::Mouse, InputCode::DeviceKind::Mouse, GamepadKind::Xbox };
        mouse.NotRead = { "Scrolling sideways (layers hear it, but no action can use it)", "More than two side buttons" };
        mouse.Width = 7.0f;
        mouse.Height = 7.5f;

        mouse.Controls = {
            { MouseCode::ButtonLeft, "Left button", Str::Mouse, 1.0f, 0.0f, 2.0f, 3.0f },
            { MouseCode::ButtonRight, "Right button", Str::Mouse, 4.0f, 0.0f, 2.0f, 3.0f },
            { MouseCode::ButtonMiddle, "Middle", Str::Mouse, 3.0f, 1.0f, 1.0f, 1.0f },
            { MouseCode::WheelUp, "Up", Str::Mouse, 3.0f, 0.0f, 1.0f, 1.0f },
            { MouseCode::WheelDown, "Down", Str::Mouse, 3.0f, 2.0f, 1.0f, 1.0f },
            { MouseCode::ButtonNext, "Front side", Str::Mouse, 0.0f, 3.2f, 1.0f, 1.4f },
            { MouseCode::ButtonLast, "Back side", Str::Mouse, 0.0f, 4.7f, 1.0f, 1.4f },
            { MouseCode::Move, "Move", Str::Mouse, 1.2f, 3.2f, 4.6f, 3.8f }
        };

        return mouse;
    }

    static ControlSurface MakeGamepad(GamepadKind kind, const std::string& name, const std::vector<std::string>& notRead) {
        using G = GamepadCode;

        ControlSurface gamepad { name, InputCode::DeviceKind::Gamepad, kind };
        gamepad.NotRead = notRead;
        gamepad.NotRead.push_back("Rumble (Thane can't shake a gamepad yet)");
        gamepad.Width = 16.0f;
        gamepad.Height = 9.0f;

        bool isPlayStation = kind == GamepadKind::PlayStation;
        InputPrompts::SetGamepadKind(kind);
        auto add = [&](G input, const std::string& group, float x, float y, float width, float height, bool isRound) {
            gamepad.Controls.push_back({ input, InputPrompts::GetText(input), group, x, y, width, height, isRound });
        };

        add(G::South, Str::Buttons, 12.5f, 5.0f, 1.1f, 1.1f, true);
        add(G::East, Str::Buttons, 13.7f, 3.8f, 1.1f, 1.1f, true);
        add(G::West, Str::Buttons, 11.3f, 3.8f, 1.1f, 1.1f, true);
        add(G::North, Str::Buttons, 12.5f, 2.6f, 1.1f, 1.1f, true);
        add(G::LeftShoulder, Str::Buttons, 1.5f, 1.2f, 3.0f, 0.8f, false);
        add(G::RightShoulder, Str::Buttons, 11.5f, 1.2f, 3.0f, 0.8f, false);
        add(G::Select, Str::Buttons, 5.2f, 2.6f, 1.2f, 0.8f, false);
        add(G::Start, Str::Buttons, 9.6f, 2.6f, 1.2f, 0.8f, false);
        if (isPlayStation)
            add(G::TouchpadPress, Str::Buttons, 6.6f, 2.4f, 2.8f, 1.8f, false);

        std::pair<float, float> upperLeft = { 1.7f, 2.8f };
        std::pair<float, float> lowerLeft = { 4.4f, 5.7f };
        auto [dpadX, dpadY] = isPlayStation ? upperLeft : lowerLeft;
        auto [stickX, stickY] = isPlayStation ? lowerLeft : upperLeft;

        add(G::DPad, Str::Sticks, dpadX, dpadY, 2.6f, 2.6f, false);
        add(G::LeftStick, Str::Sticks, stickX, stickY, 2.6f, 2.6f, true);
        add(G::RightStick, Str::Sticks, 9.0f, 5.7f, 2.6f, 2.6f, true);
        add(G::LeftStickPress, Str::Buttons, stickX + 0.8f, stickY + 0.8f, 1.0f, 1.0f, true);
        add(G::RightStickPress, Str::Buttons, 9.8f, 6.5f, 1.0f, 1.0f, true);

        add(G::LeftTrigger, Str::Triggers, 1.5f, 0.0f, 3.0f, 1.0f, false);
        add(G::RightTrigger, Str::Triggers, 11.5f, 0.0f, 3.0f, 1.0f, false);
        InputPrompts::SetGamepadKind({});

        return gamepad;
    }

    const std::vector<ControlSurface>& ControlSurface::GetAll() {
        static const std::vector<ControlSurface> s_All = {
            MakeKeyboard(),
            MakeMouse(),
            MakeGamepad(GamepadKind::Xbox, "Xbox gamepad", { "Xbox button", "Share button", "Paddles (Elite)" }),
            MakeGamepad(GamepadKind::PlayStation, "PlayStation gamepad", { "PS button", "Mute button", "Fingers on the touchpad", "Motion", "Paddles and Fn buttons (Edge)" }),
            MakeGamepad(GamepadKind::Switch, "Switch gamepad", { "Home button", "Capture button", "C button", "GL and GR", "Motion" })
        };

        return s_All;
    }

    const ControlSurface& ControlSurface::Find(InputCode::DeviceKind device, GamepadKind kind) {
        auto found = std::find_if(GetAll().begin(), GetAll().end(), [&](const ControlSurface& surface) {
            return surface.Device == device && (!surface.IsGamepad() || surface.Kind == kind);
        });

        return found == GetAll().end() ? GetAll().front() : *found;
    }

    const SurfaceControl* ControlSurface::FindControl(const InputCode& input) const {
        auto found = std::find_if(Controls.begin(), Controls.end(), [&](const SurfaceControl& control) { return control.Input == input; });
        return found == Controls.end() ? nullptr : &*found;
    }
}
