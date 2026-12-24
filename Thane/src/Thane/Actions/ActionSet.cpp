#include "ActionSet.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/StringOps.h>
#include <Utils/TextYAML.h>
#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr char s_DefaultName[]  = "Action";
    static constexpr char s_UnknownInput[] = " isn't an input. Did you mean ";
    static constexpr char s_WrongKind[]    = " doesn't fit an action of the kind ";
    static constexpr char s_NeedsTime[]    = " needs a time above zero";
    static constexpr char s_NeedsTimes[]   = " needs Delay and Every, both above zero";

    StrKey( Blocks   );

    StrKey( Actions  );
    StrKey( Name     );
    StrKey( Kind     );
    StrKey( Inputs   );
    StrKey( When     );
    StrKey( Delay    );
    StrKey( Every    );

    StrKey( Negative );
    StrKey( Positive );

    StrKey( Up       );
    StrKey( Down     );
    StrKey( Left     );
    StrKey( Right    );

    static const EnumNames<ActionBlocks> s_BlocksNames = {
        THN_NAME(ActionBlocks, SameInputs), THN_NAME(ActionBlocks, Everything), THN_NAME(ActionBlocks, Nothing)
    };

    static const EnumNames<ActionRule> s_RuleNames = {
        THN_NAME(ActionRule, Press), THN_NAME(ActionRule, Hold), THN_NAME(ActionRule, Tap), THN_NAME(ActionRule, DoubleTap),
        THN_NAME(ActionRule, Repeat), THN_NAME(ActionRule, Toggle)
    };

    static YAML::Node SaveInput(const ActionInput& input) {
        if (input.IsSingle())
            return YAML::Node(input.Codes[0].GetName());

        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);

        if (input.IsPair()) {
            saved[StrKey::Negative] = input.Codes[0].GetName();
            saved[StrKey::Positive] = input.Codes[1].GetName();
        } else {
            saved[StrKey::Up] = input.Codes[0].GetName();
            saved[StrKey::Down] = input.Codes[1].GetName();
            saved[StrKey::Left] = input.Codes[2].GetName();
            saved[StrKey::Right] = input.Codes[3].GetName();
        }

        return saved;
    }

    static InputCode LoadCode(const YAML::Node& saved) {
        return InputCode::FromName(saved.as<std::string>());
    }

    static ActionInput LoadInput(const YAML::Node& saved) {
        if (!saved.IsMap())
            return LoadCode(saved);

        if (saved[StrKey::Negative])
            return ActionInput::Axis(LoadCode(saved[StrKey::Negative]), LoadCode(saved[StrKey::Positive]));

        return ActionInput::Axis2D(LoadCode(saved[StrKey::Up]), LoadCode(saved[StrKey::Down]), LoadCode(saved[StrKey::Left]), LoadCode(saved[StrKey::Right]));
    }

    static YAML::Node SaveWhen(const ActionWhen& when) {
        if (!when.NeedsTime())
            return YAML::Node(s_RuleNames.at(when.Rule));

        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);

        YAML::Node time = saved[s_RuleNames.at(when.Rule)];
        if (when.Rule == ActionRule::Repeat) {
            time[StrKey::Delay] = when.Seconds;
            time[StrKey::Every] = when.Every;
        } else {
            time = when.Seconds;
        }

        return saved;
    }

    template<typename T>
    static bool LoadName(const YAML::Node& saved, const EnumNames<T>& names, const std::string& owner, T& value) {
        std::string name = ReadText(saved);
        if (name.empty() || FindByName(names, name, value))
            return true;

        std::vector<std::string> known;
        for (const auto& [knownValue, knownName] : names)
            known.push_back(knownName);

        LOG_ERR("[Actions] %s: %s isn't known here. Did you mean %s?\n", owner.c_str(), name.c_str(), FindClosest(name, known).c_str());
        return false;
    }

    static ActionWhen LoadWhen(const YAML::Node& saved, const std::string& owner) {
        ActionWhen when;
        if (!saved || !saved.IsMap())
            return LoadName(saved, s_RuleNames, owner, when.Rule) ? when : ActionWhen();

        if (saved.size() != 1) {
            LOG_ERR("[Actions] %s: When has %zu rules, but an action has one\n", owner.c_str(), saved.size());
            return when;
        }

        const auto& setting = *saved.begin();
        if (!LoadName(setting.first, s_RuleNames, owner, when.Rule))
            return ActionWhen();

        const YAML::Node& time = setting.second;
        if (when.Rule == ActionRule::Repeat && time.IsMap()) {
            when.Seconds = time[StrKey::Delay].as<float>(0.0f);
            when.Every = time[StrKey::Every].as<float>(0.0f);
        } else {
            when.Seconds = time.as<float>(0.0f);
        }

        return when;
    }

    void ActionSet::Add(const Action& action) {
        Action added = action;
        added.Name = GetUniqueName(action.Name, s_DefaultName, m_Actions);
        m_Actions.push_back(added);

        MarkDirty();
    }

    void ActionSet::SetBlocks(ActionBlocks blocks) {
        m_Blocks = blocks;
        MarkDirty();
    }

    static InputCode FindWrongCode(const ActionInput& input) {
        auto wrong = std::find_if(input.Codes.begin(), input.Codes.end(), [](const InputCode& code) { return !ActionInput(code).Fits(ActionKind::Button); });
        return wrong == input.Codes.end() ? input.Codes.front() : *wrong;
    }

    std::vector<std::string> ActionSet::FindProblems() const {
        std::vector<std::string> problems;
        for (const Action& action : m_Actions) {
            for (const ActionInput& input : action.Inputs) {
                bool isKnown = true;
                for (const InputCode& code : input.Codes) {
                    if (code.IsKnown())
                        continue;

                    problems.push_back(action.Name + ": " + code.GetName() + s_UnknownInput + InputCode::FindSimilarName(code.GetName()) + "?");
                    isKnown = false;
                }

                if (isKnown && !input.Fits(action.Kind))
                    problems.push_back(action.Name + ": " + FindWrongCode(input).GetName() + s_WrongKind + ActionKindNames.at(action.Kind));
            }

            const ActionWhen& when = action.When;
            if (!when.FitsKind(action.Kind))
                problems.push_back(action.Name + ": " + s_RuleNames.at(when.Rule) + s_WrongKind + ActionKindNames.at(action.Kind));
            else if (!when.HasNeededTime())
                problems.push_back(action.Name + ": " + s_RuleNames.at(when.Rule) + (when.Rule == ActionRule::Repeat ? s_NeedsTimes : s_NeedsTime));
        }

        return problems;
    }

    void ActionSet::Serialize(YAML::Node& data) const {
        data[StrKey::Blocks] = s_BlocksNames.at(m_Blocks);

        for (const Action& action : m_Actions) {
            YAML::Node saved;
            saved[StrKey::Name] = action.Name;
            if (action.Kind != ActionKind::Button)
                saved[StrKey::Kind] = ActionKindNames.at(action.Kind);
            if (action.When.Rule != ActionRule::Press)
                saved[StrKey::When] = SaveWhen(action.When);

            for (const ActionInput& input : action.Inputs)
                saved[StrKey::Inputs].push_back(SaveInput(input));

            data[StrKey::Actions].push_back(saved);
        }
    }

    bool ActionSet::Deserialize(const YAML::Node& data, uint32_t version) {
        std::string file = GetFilePath().u8string();
        if (!LoadName(data[StrKey::Blocks], s_BlocksNames, file, m_Blocks))
            return false;

        for (const YAML::Node& saved : data[StrKey::Actions]) {
            Action action(ReadText(saved[StrKey::Name]));
            std::string owner = file + ": " + action.Name;

            if (!LoadName(saved[StrKey::Kind], ActionKindNames, owner, action.Kind))
                return false;
            action.When = LoadWhen(saved[StrKey::When], owner);

            for (const YAML::Node& input : saved[StrKey::Inputs])
                action.Inputs.push_back(LoadInput(input));

            Add(action);
        }

        for (const std::string& problem : FindProblems())
            LOG_ERR("[Actions] %s: %s\n", file.c_str(), problem.c_str());

        return true;
    }
}
