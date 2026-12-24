#include "ActionSet.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>
#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr char s_DefaultName[]  = "Action";
    static constexpr char s_UnknownInput[] = " isn't an input. Did you mean ";
    static constexpr char s_WrongKind[]    = " doesn't fit an action of the kind ";

    StrKey( Blocks   );

    StrKey( Actions  );
    StrKey( Name     );
    StrKey( Kind     );
    StrKey( Inputs   );

    StrKey( Negative );
    StrKey( Positive );

    StrKey( Up       );
    StrKey( Down     );
    StrKey( Left     );
    StrKey( Right    );

    static const EnumNames<ActionBlocks> s_BlocksNames = {
        THN_NAME(ActionBlocks, SameInputs), THN_NAME(ActionBlocks, Everything), THN_NAME(ActionBlocks, Nothing)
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

    std::vector<std::string> ActionSet::FindInputProblems() const {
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

            for (const ActionInput& input : action.Inputs)
                saved[StrKey::Inputs].push_back(SaveInput(input));

            data[StrKey::Actions].push_back(saved);
        }
    }

    bool ActionSet::Deserialize(const YAML::Node& data, uint32_t version) {
        if (data[StrKey::Blocks] && !FindByName(s_BlocksNames, data[StrKey::Blocks].as<std::string>(), m_Blocks))
            return false;

        for (const YAML::Node& saved : data[StrKey::Actions]) {
            Action action(ReadText(saved[StrKey::Name]));
            if (saved[StrKey::Kind] && !FindByName(ActionKindNames, saved[StrKey::Kind].as<std::string>(), action.Kind))
                return false;

            for (const YAML::Node& input : saved[StrKey::Inputs])
                action.Inputs.push_back(LoadInput(input));

            Add(action);
        }

        for (const std::string& problem : FindInputProblems())
            LOG_ERR("[Actions] %s: %s\n", GetFilePath().u8string().c_str(), problem.c_str());

        return true;
    }
}
