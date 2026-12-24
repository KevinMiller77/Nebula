#include "InputPrompts.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <set>
#include <utility>

#include <Actions/Actions.h>
#include <Asset/AssetFile.h>
#include <Core/EngineAssets.h>
#include <Core/PlatformInfo.h>
#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>

namespace Thane {
    Str( Keyboard );
    Str( Mouse    );

    static constexpr char s_SetFolder[]    = "prompts/";
    static constexpr char s_NumberPad[]    = "KP";
    static constexpr char s_NumberPadKey[] = "Num ";

#if defined(THN_PLATFORM_MACOS)
    static constexpr char s_SuperKey[] = "Command";
#else
    static constexpr char s_SuperKey[] = "Windows";
#endif

    static const EnumNames<GamepadKind> s_GamepadKindNames = {
        THN_NAME(GamepadKind, Xbox), THN_NAME(GamepadKind, PlayStation), THN_NAME(GamepadKind, Switch)
    };

    static const EnumNames<KeyCode> s_PrintedOnKeys = {
        { KeyCode::KPDecimal, "Num ." }, { KeyCode::KPDivide, "Num /" }, { KeyCode::KPMultiply, "Num *" },
        { KeyCode::KPSubtract, "Num -" }, { KeyCode::KPAdd, "Num +" },
        { KeyCode::LeftSuper, s_SuperKey }, { KeyCode::RightSuper, s_SuperKey }
    };

    static const std::map<GamepadKind, EnumNames<GamepadCode>> s_PrintedOnGamepads = {
        { GamepadKind::Xbox, {
            { GamepadCode::South, "A" }, { GamepadCode::East, "B" }, { GamepadCode::West, "X" }, { GamepadCode::North, "Y" },
            { GamepadCode::Start, "Menu" }, { GamepadCode::Select, "View" },
            { GamepadCode::LeftShoulder, "LB" }, { GamepadCode::RightShoulder, "RB" }, { GamepadCode::LeftTrigger, "LT" }, { GamepadCode::RightTrigger, "RT" },
            { GamepadCode::LeftStickPress, "LS" }, { GamepadCode::RightStickPress, "RS" }
        } },
        { GamepadKind::PlayStation, {
            { GamepadCode::South, "Cross" }, { GamepadCode::East, "Circle" }, { GamepadCode::West, "Square" }, { GamepadCode::North, "Triangle" },
            { GamepadCode::Start, "Options" }, { GamepadCode::Select, "Create" },
            { GamepadCode::LeftShoulder, "L1" }, { GamepadCode::RightShoulder, "R1" }, { GamepadCode::LeftTrigger, "L2" }, { GamepadCode::RightTrigger, "R2" },
            { GamepadCode::LeftStickPress, "L3" }, { GamepadCode::RightStickPress, "R3" }
        } },
        { GamepadKind::Switch, {
            { GamepadCode::South, "B" }, { GamepadCode::East, "A" }, { GamepadCode::West, "Y" }, { GamepadCode::North, "X" },
            { GamepadCode::Start, "Plus" }, { GamepadCode::Select, "Minus" },
            { GamepadCode::LeftShoulder, "L" }, { GamepadCode::RightShoulder, "R" }, { GamepadCode::LeftTrigger, "ZL" }, { GamepadCode::RightTrigger, "ZR" }
        } }
    };

    static GamepadKind s_GamepadKind = GamepadKind::Xbox;

    Ref<PromptSet> InputPrompts::GetPromptSet(InputCode::DeviceKind device) {
        static std::map<std::string, Ref<PromptSet>> s_Sets;

        std::string name = device == InputCode::DeviceKind::Gamepad ? s_GamepadKindNames.at(s_GamepadKind) : Str::Keyboard;
        auto known = s_Sets.find(name);
        if (known == s_Sets.end())
            known = s_Sets.insert({ name, AssetFile::Load<PromptSet>(EngineAssets::Path(s_SetFolder + name + AssetExtensions::Thebble)) }).first;

        return known->second;
    }

    bool InputPrompts::HasPicture(const InputCode& input) {
        Ref<PromptSet> set = GetPromptSet(input.Device);
        return set && set->GetRegion(input);
    }

    Ref<Texture2D> InputPrompts::GetPicture(const InputCode& input) {
        Ref<PromptSet> set = GetPromptSet(input.Device);
        return set ? set->GetPicture(input) : nullptr;
    }

    static std::string SplitIntoWords(const std::string& name) {
        std::string words;
        for (char letter : name) {
            if (!words.empty() && std::isupper((unsigned char)letter) && std::islower((unsigned char)words.back()))
                words += ' ';
            words += letter;
        }

        return words;
    }

    static std::string GetKeyText(KeyCode key, const std::string& name) {
        auto printed = s_PrintedOnKeys.find(key);
        if (printed != s_PrintedOnKeys.end())
            return printed->second;

        if (key >= KeyCode::D0 && key <= KeyCode::D9)
            return name.substr(1);

        if (name.rfind(s_NumberPad, 0) == 0)
            return s_NumberPadKey + name.substr(std::size(s_NumberPad) - 1);

        return SplitIntoWords(name);
    }

    static std::string GetGamepadText(GamepadCode input, const std::string& name) {
        const EnumNames<GamepadCode>& printed = s_PrintedOnGamepads.at(s_GamepadKind);
        auto found = printed.find(input);

        return found == printed.end() ? SplitIntoWords(name) : found->second;
    }

    // What a player calls it: Left Shift, 1, Num 1, Mouse Left, and for Pad.South A, Cross or B.
    std::string InputPrompts::GetText(const InputCode& input) {
        std::string fullName = input.GetName();
        std::string name = fullName.substr(fullName.find('.') + 1);

        switch (input.Device) {
            case InputCode::DeviceKind::Keyboard: return GetKeyText((KeyCode)input.Code, name);
            case InputCode::DeviceKind::Mouse:    return std::string(Str::Mouse) + ' ' + SplitIntoWords(name);
            case InputCode::DeviceKind::Gamepad:  return GetGamepadText((GamepadCode)input.Code, name);
            default:                              return fullName;
        }
    }

    // What to show for an action: its first input on keyboard or mouse, or else its first one. Four keys come as up, left, down, right.
    std::vector<InputCode> InputPrompts::GetInputs(const std::string& action) {
        std::vector<ActionInput> inputs = Actions::GetInputs(action);
        if (inputs.empty())
            return {};

        auto shown = std::find_if(inputs.begin(), inputs.end(), [](const ActionInput& input) {
            return input.Codes.front().Device != InputCode::DeviceKind::Gamepad;
        });
        if (shown == inputs.end())
            shown = inputs.begin();

        if (shown->IsFourWay())
            std::swap(shown->Codes[1], shown->Codes[2]);

        return shown->Codes;
    }

    Ref<Texture2D> InputPrompts::GetPicture(const std::string& action) {
        std::vector<InputCode> inputs = GetInputs(action);
        return inputs.empty() ? nullptr : GetPicture(inputs.front());
    }

    std::string InputPrompts::GetText(const std::string& action) {
        std::string text;
        for (const InputCode& input : GetInputs(action))
            text += (text.empty() ? "" : " ") + GetText(input);

        return text.empty() ? action : text;
    }

    std::string InputPrompts::FindSimilarName(const std::string& inputOrAction, const std::vector<std::string>& actions) {
        std::vector<std::string> names = InputCode::GetAllNames();
        names.insert(names.begin(), actions.begin(), actions.end());

        return FindClosest(inputOrAction, names);
    }

    static void ReportUnknownName(const std::string& name) {
        static std::set<std::string> s_Reported;
        if (s_Reported.insert(name).second)
            LOG_ERR("[Prompts] A text has {%s}, which is no action or input. Did you mean {%s}?\n", name.c_str(), InputPrompts::FindSimilarName(name, Actions::GetKnownNames()).c_str());
    }

    // For a name in a text: Key.E, or an action. Nothing if there is neither, and an empty list for an action without inputs.
    std::optional<std::vector<InputCode>> InputPrompts::FindInputs(const std::string& inputOrAction) {
        InputCode input = InputCode::FromName(inputOrAction);
        if (input.IsKnown())
            return std::vector<InputCode> { input };

        if (Actions::IsKnown(inputOrAction))
            return GetInputs(inputOrAction);

        ReportUnknownName(inputOrAction);
        return std::nullopt;
    }

    void InputPrompts::SetGamepadKind(GamepadKind kind) {
        s_GamepadKind = kind;
    }

    GamepadKind InputPrompts::GetGamepadKind() {
        return s_GamepadKind;
    }
}
