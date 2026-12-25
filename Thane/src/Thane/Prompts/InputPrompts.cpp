#include "InputPrompts.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>
#include <set>
#include <utility>

#include <Actions/Actions.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetManager.h>
#include <Core/EngineAssets.h>
#include <Core/InputSettings.h>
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
            { GamepadCode::LeftStickPress, "L3" }, { GamepadCode::RightStickPress, "R3" },
            { GamepadCode::TouchpadPress, "Touchpad" }
        } },
        { GamepadKind::Switch, {
            { GamepadCode::South, "B" }, { GamepadCode::East, "A" }, { GamepadCode::West, "Y" }, { GamepadCode::North, "X" },
            { GamepadCode::Start, "Plus" }, { GamepadCode::Select, "Minus" },
            { GamepadCode::LeftShoulder, "L" }, { GamepadCode::RightShoulder, "R" }, { GamepadCode::LeftTrigger, "ZL" }, { GamepadCode::RightTrigger, "ZR" }
        } }
    };

    static std::optional<GamepadKind> s_ChosenKind;

    // Asks the asset manager every time, so a set that is saved or opened again is noticed. One that can't be used is reported once.
    static Ref<PromptSet> LoadGameSet(const GUID& id) {
        static std::map<GUID, Ref<PromptSet>> s_KeptLoaded;
        static std::set<GUID> s_Missing;
        static std::set<GUID> s_Broken;

        bool exists = AssetManager::Exists<PromptSet>(id);
        if (s_Broken.count(id) > 0 || (!exists && s_Missing.count(id) > 0))
            return nullptr;

        Ref<PromptSet> set = AssetManager::Load<PromptSet>(id);
        if (set->GetID() != id) {
            (exists ? s_Broken : s_Missing).insert(id);
            return nullptr;
        }

        s_KeptLoaded[id] = set;
        return set;
    }

    static Ref<PromptSet> LoadEngineSet(const std::string& name) {
        static std::map<std::string, Ref<PromptSet>> s_Sets;

        auto known = s_Sets.find(name);
        if (known == s_Sets.end())
            known = s_Sets.insert({ name, AssetFile::Load<PromptSet>(EngineAssets::Path(s_SetFolder + name + AssetExtensions::Thebble)) }).first;

        return known->second;
    }

    // The one the game brings comes first. What it doesn't have is taken from the engine's.
    std::vector<Ref<PromptSet>> InputPrompts::GetPromptSets(InputCode::DeviceKind device) {
        std::vector<Ref<PromptSet>> sets;

        GUID gameSet = InputSettings::GetCurrent().GetPrompts(device, GetGamepadKind());
        if (Ref<PromptSet> set = gameSet.IsValid() ? LoadGameSet(gameSet) : nullptr)
            sets.push_back(set);

        bool isGamepad = device == InputCode::DeviceKind::Gamepad;
        if (Ref<PromptSet> engineSet = LoadEngineSet(isGamepad ? GamepadKindNames.at(GetGamepadKind()) : Str::Keyboard))
            sets.push_back(engineSet);

        return sets;
    }

    std::optional<Vec2i> InputPrompts::GetPictureSize(const InputCode& input) {
        for (const Ref<PromptSet>& set : GetPromptSets(input.Device)) {
            if (std::optional<Recti> region = set->GetRegion(input))
                return Vec2i(region->Width, region->Height);
        }

        return std::nullopt;
    }

    Ref<Texture2D> InputPrompts::GetPicture(const InputCode& input) {
        for (const Ref<PromptSet>& set : GetPromptSets(input.Device)) {
            if (Ref<Texture2D> picture = set->GetPicture(input))
                return picture;
        }

        return nullptr;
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
        const EnumNames<GamepadCode>& printed = s_PrintedOnGamepads.at(InputPrompts::GetGamepadKind());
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

    static bool IsOnGamepadInUse(const InputCode& input) {
        bool isMissing = input == GamepadCode::TouchpadPress && InputPrompts::GetGamepadKind() != GamepadKind::PlayStation;
        return input.Device == InputCode::DeviceKind::Gamepad && !isMissing;
    }

    // What to show for an action: its first input on the device in use, or else its first one. Four keys come as up, left, down, right.
    std::vector<InputCode> InputPrompts::GetInputs(const std::string& action) {
        std::vector<ActionInput> inputs = Actions::GetInputs(action);
        if (inputs.empty())
            return {};

        bool usesGamepad = Actions::GetDevice() == InputDevice::Gamepad;
        auto shown = std::find_if(inputs.begin(), inputs.end(), [&](const ActionInput& input) {
            const InputCode& code = input.Codes.front();
            return usesGamepad ? IsOnGamepadInUse(code) : code.Device != InputCode::DeviceKind::Gamepad;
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

    // Without one, prompts show the gamepad the player used last
    void InputPrompts::SetGamepadKind(std::optional<GamepadKind> kind) {
        s_ChosenKind = kind;
    }

    GamepadKind InputPrompts::GetGamepadKind() {
        return s_ChosenKind.value_or(Actions::GetGamepadKind());
    }
}
