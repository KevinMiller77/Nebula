#include "InputCodes.h"

#include <map>
#include <tuple>
#include <vector>

#include <Core/ThaneCommon.h>
#include <Utils/StringOps.h>

#define THN_BUTTON(name) { MouseCode::Button##name, #name }

namespace Thane {
    Str( Key   );
    Str( Mouse );
    Str( Pad   );

    static constexpr char s_Separator[] = ".";

    static const EnumNames<KeyCode> s_KeyNames = {
        THN_NAME(KeyCode, A), THN_NAME(KeyCode, B), THN_NAME(KeyCode, C), THN_NAME(KeyCode, D), THN_NAME(KeyCode, E),
        THN_NAME(KeyCode, F), THN_NAME(KeyCode, G), THN_NAME(KeyCode, H), THN_NAME(KeyCode, I), THN_NAME(KeyCode, J),
        THN_NAME(KeyCode, K), THN_NAME(KeyCode, L), THN_NAME(KeyCode, M), THN_NAME(KeyCode, N), THN_NAME(KeyCode, O),
        THN_NAME(KeyCode, P), THN_NAME(KeyCode, Q), THN_NAME(KeyCode, R), THN_NAME(KeyCode, S), THN_NAME(KeyCode, T),
        THN_NAME(KeyCode, U), THN_NAME(KeyCode, V), THN_NAME(KeyCode, W), THN_NAME(KeyCode, X), THN_NAME(KeyCode, Y),
        THN_NAME(KeyCode, Z), THN_NAME(KeyCode, D0), THN_NAME(KeyCode, D1), THN_NAME(KeyCode, D2), THN_NAME(KeyCode, D3),
        THN_NAME(KeyCode, D4), THN_NAME(KeyCode, D5), THN_NAME(KeyCode, D6), THN_NAME(KeyCode, D7), THN_NAME(KeyCode, D8),
        THN_NAME(KeyCode, D9), THN_NAME(KeyCode, F1), THN_NAME(KeyCode, F2), THN_NAME(KeyCode, F3), THN_NAME(KeyCode, F4),
        THN_NAME(KeyCode, F5), THN_NAME(KeyCode, F6), THN_NAME(KeyCode, F7), THN_NAME(KeyCode, F8), THN_NAME(KeyCode, F9),
        THN_NAME(KeyCode, F10), THN_NAME(KeyCode, F11), THN_NAME(KeyCode, F12), THN_NAME(KeyCode, F13),
        THN_NAME(KeyCode, F14), THN_NAME(KeyCode, F15), THN_NAME(KeyCode, F16), THN_NAME(KeyCode, F17),
        THN_NAME(KeyCode, F18), THN_NAME(KeyCode, F19), THN_NAME(KeyCode, F20), THN_NAME(KeyCode, F21),
        THN_NAME(KeyCode, F22), THN_NAME(KeyCode, F23), THN_NAME(KeyCode, F24), THN_NAME(KeyCode, F25),
        THN_NAME(KeyCode, Space), THN_NAME(KeyCode, Enter), THN_NAME(KeyCode, Escape), THN_NAME(KeyCode, Tab),
        THN_NAME(KeyCode, Backspace), THN_NAME(KeyCode, Insert), THN_NAME(KeyCode, Delete), THN_NAME(KeyCode, Left),
        THN_NAME(KeyCode, Right), THN_NAME(KeyCode, Up), THN_NAME(KeyCode, Down), THN_NAME(KeyCode, PageUp),
        THN_NAME(KeyCode, PageDown), THN_NAME(KeyCode, Home), THN_NAME(KeyCode, End), THN_NAME(KeyCode, CapsLock),
        THN_NAME(KeyCode, ScrollLock), THN_NAME(KeyCode, NumLock), THN_NAME(KeyCode, PrintScreen), THN_NAME(KeyCode, Pause),
        THN_NAME(KeyCode, LeftShift), THN_NAME(KeyCode, RightShift), THN_NAME(KeyCode, LeftControl),
        THN_NAME(KeyCode, RightControl), THN_NAME(KeyCode, Alt), THN_NAME(KeyCode, LeftSuper), THN_NAME(KeyCode, RightSuper),
        THN_NAME(KeyCode, Apostrophe), THN_NAME(KeyCode, Comma), THN_NAME(KeyCode, Minus), THN_NAME(KeyCode, Period),
        THN_NAME(KeyCode, Slash), THN_NAME(KeyCode, Semicolon), THN_NAME(KeyCode, Equal), THN_NAME(KeyCode, LeftBracket),
        THN_NAME(KeyCode, Backslash), THN_NAME(KeyCode, RightBracket), THN_NAME(KeyCode, GraveAccent),
        THN_NAME(KeyCode, KP0), THN_NAME(KeyCode, KP1), THN_NAME(KeyCode, KP2), THN_NAME(KeyCode, KP3),
        THN_NAME(KeyCode, KP4), THN_NAME(KeyCode, KP5), THN_NAME(KeyCode, KP6), THN_NAME(KeyCode, KP7),
        THN_NAME(KeyCode, KP8), THN_NAME(KeyCode, KP9), THN_NAME(KeyCode, KPDecimal), THN_NAME(KeyCode, KPDivide),
        THN_NAME(KeyCode, KPMultiply), THN_NAME(KeyCode, KPSubtract), THN_NAME(KeyCode, KPAdd), THN_NAME(KeyCode, KPEnter),
        THN_NAME(KeyCode, World1), THN_NAME(KeyCode, World2)
    };

    static const EnumNames<MouseCode> s_MouseNames = {
        THN_BUTTON(Left), THN_BUTTON(Right), THN_BUTTON(Middle), THN_BUTTON(Next), THN_BUTTON(Last),
        THN_NAME(MouseCode, WheelUp), THN_NAME(MouseCode, WheelDown), THN_NAME(MouseCode, Wheel),
        THN_NAME(MouseCode, Move)
    };

    static const EnumNames<GamepadCode> s_GamepadNames = {
        THN_NAME(GamepadCode, South), THN_NAME(GamepadCode, East), THN_NAME(GamepadCode, West), THN_NAME(GamepadCode, North),
        THN_NAME(GamepadCode, Start), THN_NAME(GamepadCode, Select),
        THN_NAME(GamepadCode, LeftShoulder), THN_NAME(GamepadCode, RightShoulder),
        THN_NAME(GamepadCode, LeftStickPress), THN_NAME(GamepadCode, RightStickPress), THN_NAME(GamepadCode, TouchpadPress),
        THN_NAME(GamepadCode, DPad), THN_NAME(GamepadCode, LeftStick), THN_NAME(GamepadCode, RightStick),
        THN_NAME(GamepadCode, LeftTrigger), THN_NAME(GamepadCode, RightTrigger),
        THN_NAME(GamepadCode, LeftStickX), THN_NAME(GamepadCode, LeftStickY),
        THN_NAME(GamepadCode, RightStickX), THN_NAME(GamepadCode, RightStickY),
        THN_NAME(GamepadCode, DPadUp), THN_NAME(GamepadCode, DPadDown),
        THN_NAME(GamepadCode, DPadLeft), THN_NAME(GamepadCode, DPadRight)
    };

    template<typename T>
    static void AddNames(std::map<std::string, InputCode>& all, const std::string& device, const EnumNames<T>& names) {
        for (const auto& [code, name] : names)
            all.insert({ device + s_Separator + name, code });
    }

    static const std::map<std::string, InputCode>& GetAllByName() {
        static const std::map<std::string, InputCode> s_All = [] {
            std::map<std::string, InputCode> all;
            AddNames(all, Str::Key, s_KeyNames);
            AddNames(all, Str::Mouse, s_MouseNames);
            AddNames(all, Str::Pad, s_GamepadNames);

            return all;
        }();

        return s_All;
    }

    InputCode InputCode::FromName(const std::string& name) {
        auto known = GetAllByName().find(name);
        if (known != GetAllByName().end())
            return known->second;

        InputCode unknown(KeyCode::Space);
        unknown.Device = DeviceKind::Unknown;
        unknown.UnknownName = name;

        return unknown;
    }

    std::string InputCode::GetName() const {
        for (const auto& [name, input] : GetAllByName()) {
            if (input == *this)
                return name;
        }

        return UnknownName;
    }

    std::vector<std::string> InputCode::GetAllNames() {
        std::vector<std::string> names;
        for (const auto& [name, input] : GetAllByName())
            names.push_back(name);

        return names;
    }

    std::string InputCode::FindSimilarName(const std::string& name) {
        return FindClosest(name, GetAllNames());
    }

    const EnumNames<KeyCode>& InputCode::GetKeyNames() {
        return s_KeyNames;
    }

    const EnumNames<MouseCode>& InputCode::GetMouseNames() {
        return s_MouseNames;
    }

    const EnumNames<GamepadCode>& InputCode::GetGamepadNames() {
        return s_GamepadNames;
    }

    bool InputCode::operator==(const InputCode& other) const {
        return std::tie(Device, Code, UnknownName) == std::tie(other.Device, other.Code, other.UnknownName);
    }

    bool InputCode::operator<(const InputCode& other) const {
        return std::tie(Device, Code, UnknownName) < std::tie(other.Device, other.Code, other.UnknownName);
    }
}
