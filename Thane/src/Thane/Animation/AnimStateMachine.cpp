#include "AnimStateMachine.h"

#include <map>

#include <yaml-cpp/yaml.h>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr char s_AnyStateName[] = "*";

    namespace StateMachineKeys {
        constexpr char Source[]      = "Source";
        constexpr char EntryState[]  = "EntryState";

        constexpr char States[]      = "States";
        constexpr char Name[]        = "Name";
        constexpr char Sequence[]    = "Sequence";
        constexpr char PlayRate[]    = "PlayRate";

        constexpr char Transitions[] = "Transitions";
        constexpr char From[]        = "From";
        constexpr char To[]          = "To";
        constexpr char Conditions[]  = "Conditions";
    }

    namespace ConditionKeys {
        constexpr char Type[]    = "Type";
        constexpr char Param[]   = "Param";
        constexpr char Compare[] = "Compare";
        constexpr char Value[]   = "Value";
    }

    namespace ConditionTypeNames {
        constexpr char Float[]         = "Float";
        constexpr char Bool[]          = "Bool";
        constexpr char Trigger[]       = "Trigger";
        constexpr char SequenceEnded[] = "SequenceEnded";
    }

    static const std::map<AnimCondition::Kind, std::string> s_KindNames = {
        { AnimCondition::Kind::Float,         ConditionTypeNames::Float },
        { AnimCondition::Kind::Bool,          ConditionTypeNames::Bool },
        { AnimCondition::Kind::Trigger,       ConditionTypeNames::Trigger },
        { AnimCondition::Kind::SequenceEnded, ConditionTypeNames::SequenceEnded }
    };

    static const std::map<AnimCompare, std::string> s_CompareNames = {
        { AnimCompare::Greater,      ">" },
        { AnimCompare::GreaterEqual, ">=" },
        { AnimCompare::Less,         "<" },
        { AnimCompare::LessEqual,    "<=" },
        { AnimCompare::Equal,        "==" },
        { AnimCompare::NotEqual,     "!=" }
    };

    template<typename T>
    static bool FindByName(const std::map<T, std::string>& names, const std::string& name, T& found) {
        for (const auto& [value, valueName] : names) {
            if (valueName == name) {
                found = value;
                return true;
            }
        }

        return false;
    }

    static YAML::Node SaveCondition(const AnimCondition& condition) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[ConditionKeys::Type] = s_KindNames.at(condition.Type);

        if (condition.Type != AnimCondition::Kind::SequenceEnded)
            saved[ConditionKeys::Param] = condition.Param;

        if (condition.Type == AnimCondition::Kind::Bool)
            saved[ConditionKeys::Value] = condition.BoolValue;

        if (condition.Type == AnimCondition::Kind::Float) {
            saved[ConditionKeys::Compare] = s_CompareNames.at(condition.Op);
            saved[ConditionKeys::Value] = condition.Value;
        }

        return saved;
    }

    static bool LoadCondition(const YAML::Node& saved, AnimCondition& condition) {
        if (!FindByName(s_KindNames, saved[ConditionKeys::Type].as<std::string>(), condition.Type))
            return false;

        if (condition.Type != AnimCondition::Kind::SequenceEnded)
            condition.Param = saved[ConditionKeys::Param].as<std::string>();

        if (condition.Type == AnimCondition::Kind::Bool)
            condition.BoolValue = saved[ConditionKeys::Value].as<bool>();

        if (condition.Type == AnimCondition::Kind::Float) {
            condition.Value = saved[ConditionKeys::Value].as<float>();
            return FindByName(s_CompareNames, saved[ConditionKeys::Compare].as<std::string>(), condition.Op);
        }

        return true;
    }

    AnimTransition& AnimTransition::When(const std::string& param, AnimCompare op, float value) {
        Conditions.push_back({ AnimCondition::Kind::Float, param, op, value });

        return *this;
    }

    AnimTransition& AnimTransition::WhenTrue(const std::string& param) {
        Conditions.push_back({ AnimCondition::Kind::Bool, param, AnimCompare::Equal, 0.0f, true });

        return *this;
    }

    AnimTransition& AnimTransition::WhenFalse(const std::string& param) {
        Conditions.push_back({ AnimCondition::Kind::Bool, param, AnimCompare::Equal, 0.0f, false });

        return *this;
    }

    AnimTransition& AnimTransition::OnTrigger(const std::string& param) {
        Conditions.push_back({ AnimCondition::Kind::Trigger, param });

        return *this;
    }

    AnimTransition& AnimTransition::AfterSequenceEnds() {
        Conditions.push_back({ AnimCondition::Kind::SequenceEnded });

        return *this;
    }

    uint32_t AnimStateMachine::AddState(const std::string& name, const std::string& sequenceName, float playRate) {
        m_States.push_back({ name, sequenceName, GetSource() ? GetSource()->GetSequence(sequenceName) : nullptr, playRate });
        MarkDirty();

        return (uint32_t)m_States.size() - 1;
    }

    AnimTransition& AnimStateMachine::AddTransition(const std::string& from, const std::string& to) {
        AnimTransition transition;
        transition.From = from == s_AnyStateName ? AnyState : FindState(from);
        transition.To = FindState(to);

        if (transition.To == NoState || transition.From == NoState)
            LOG_ERR("[AnimStateMachine] Transition %s -> %s names a missing state\n", from.c_str(), to.c_str());

        m_Transitions.push_back(transition);
        MarkDirty();

        return m_Transitions.back();
    }

    void AnimStateMachine::SetEntryState(const std::string& name) {
        m_EntryState = FindState(name);
        MarkDirty();
    }

    uint32_t AnimStateMachine::FindState(const std::string& name) const {
        for (uint32_t i = 0; i < m_States.size(); i++) {
            if (m_States[i].Name == name)
                return i;
        }

        return NoState;
    }

    void AnimStateMachine::Serialize(YAML::Node& data) const {
        data[StateMachineKeys::Source] = m_Source.GetID().ToString();
        if (m_EntryState < m_States.size())
            data[StateMachineKeys::EntryState] = m_States[m_EntryState].Name;

        for (const AnimState& state : m_States) {
            YAML::Node saved;
            saved[StateMachineKeys::Name] = state.Name;
            saved[StateMachineKeys::Sequence] = state.SequenceName;
            saved[StateMachineKeys::PlayRate] = state.PlayRate;

            data[StateMachineKeys::States].push_back(saved);
        }

        for (const AnimTransition& transition : m_Transitions) {
            if (transition.From == NoState || transition.To == NoState)
                continue;

            YAML::Node saved;
            saved[StateMachineKeys::From] = transition.From == AnyState ? s_AnyStateName : m_States[transition.From].Name;
            saved[StateMachineKeys::To] = m_States[transition.To].Name;
            for (const AnimCondition& condition : transition.Conditions)
                saved[StateMachineKeys::Conditions].push_back(SaveCondition(condition));

            data[StateMachineKeys::Transitions].push_back(saved);
        }
    }

    bool AnimStateMachine::Deserialize(const YAML::Node& data, uint32_t version) {
        m_Source = AssetRef<AnimSource>(GUID::FromString(data[StateMachineKeys::Source].as<std::string>()));

        for (const YAML::Node& saved : data[StateMachineKeys::States])
            AddState(saved[StateMachineKeys::Name].as<std::string>(), saved[StateMachineKeys::Sequence].as<std::string>(), saved[StateMachineKeys::PlayRate].as<float>(1.0f));

        if (data[StateMachineKeys::EntryState])
            SetEntryState(data[StateMachineKeys::EntryState].as<std::string>());

        for (const YAML::Node& saved : data[StateMachineKeys::Transitions]) {
            AnimTransition& transition = AddTransition(saved[StateMachineKeys::From].as<std::string>(), saved[StateMachineKeys::To].as<std::string>());
            if (transition.From == NoState || transition.To == NoState)
                return false;

            for (const YAML::Node& savedCondition : saved[StateMachineKeys::Conditions]) {
                if (!LoadCondition(savedCondition, transition.Conditions.emplace_back()))
                    return false;
            }
        }

        return m_EntryState != NoState;
    }
}
