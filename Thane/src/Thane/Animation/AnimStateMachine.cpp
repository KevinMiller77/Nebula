#include "AnimStateMachine.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Utils/EnumNames.h>
#include <Utils/Logging.h>
#include <Utils/UniqueName.h>

namespace Thane {
    static constexpr char s_AnyStateName[]     = "*";
    static constexpr char s_DefaultStateName[] = "State";

    StrKey( Source        );
    StrKey( EntryState    );

    StrKey( States        );
    StrKey( Name          );
    StrKey( Sequence      );
    StrKey( PlayRate      );

    StrKey( Transitions   );
    StrKey( From          );
    StrKey( To            );
    StrKey( Conditions    );

    StrKey( Type          );
    StrKey( Param         );
    StrKey( Compare       );
    StrKey( Value         );

    StrKey( Float         );
    StrKey( Bool          );
    StrKey( Trigger       );
    StrKey( SequenceEnded );

    static const EnumNames<AnimCondition::Kind> s_KindNames = {
        { AnimCondition::Kind::Float,         StrKey::Float },
        { AnimCondition::Kind::Bool,          StrKey::Bool },
        { AnimCondition::Kind::Trigger,       StrKey::Trigger },
        { AnimCondition::Kind::SequenceEnded, StrKey::SequenceEnded }
    };

    static const EnumNames<AnimCompare> s_CompareNames = {
        { AnimCompare::Greater,      ">" },
        { AnimCompare::GreaterEqual, ">=" },
        { AnimCompare::Less,         "<" },
        { AnimCompare::LessEqual,    "<=" },
        { AnimCompare::Equal,        "==" },
        { AnimCompare::NotEqual,     "!=" }
    };

    static YAML::Node SaveCondition(const AnimCondition& condition) {
        YAML::Node saved;
        saved.SetStyle(YAML::EmitterStyle::Flow);
        saved[StrKey::Type] = s_KindNames.at(condition.Type);

        if (condition.Type != AnimCondition::Kind::SequenceEnded)
            saved[StrKey::Param] = condition.Param;

        if (condition.Type == AnimCondition::Kind::Bool)
            saved[StrKey::Value] = condition.BoolValue;

        if (condition.Type == AnimCondition::Kind::Float) {
            saved[StrKey::Compare] = s_CompareNames.at(condition.Op);
            saved[StrKey::Value] = condition.Value;
        }

        return saved;
    }

    static bool LoadCondition(const YAML::Node& saved, AnimCondition& condition) {
        if (!FindByName(s_KindNames, saved[StrKey::Type].as<std::string>(), condition.Type))
            return false;

        if (condition.Type != AnimCondition::Kind::SequenceEnded)
            condition.Param = saved[StrKey::Param].as<std::string>();

        if (condition.Type == AnimCondition::Kind::Bool)
            condition.BoolValue = saved[StrKey::Value].as<bool>();

        if (condition.Type == AnimCondition::Kind::Float) {
            condition.Value = saved[StrKey::Value].as<float>();
            return FindByName(s_CompareNames, saved[StrKey::Compare].as<std::string>(), condition.Op);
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
        m_States.push_back({ GetUniqueName(name, s_DefaultStateName, m_States), sequenceName, GetSource() ? GetSource()->GetSequence(sequenceName) : nullptr, playRate });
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
        data[StrKey::Source] = m_Source;
        if (m_EntryState < m_States.size())
            data[StrKey::EntryState] = m_States[m_EntryState].Name;

        for (const AnimState& state : m_States) {
            YAML::Node saved;
            saved[StrKey::Name] = state.Name;
            saved[StrKey::Sequence] = state.SequenceName;
            saved[StrKey::PlayRate] = state.PlayRate;

            data[StrKey::States].push_back(saved);
        }

        for (const AnimTransition& transition : m_Transitions) {
            if (transition.From == NoState || transition.To == NoState)
                continue;

            YAML::Node saved;
            saved[StrKey::From] = transition.From == AnyState ? s_AnyStateName : m_States[transition.From].Name;
            saved[StrKey::To] = m_States[transition.To].Name;
            for (const AnimCondition& condition : transition.Conditions)
                saved[StrKey::Conditions].push_back(SaveCondition(condition));

            data[StrKey::Transitions].push_back(saved);
        }
    }

    bool AnimStateMachine::Deserialize(const YAML::Node& data, uint32_t version) {
        m_Source = data[StrKey::Source].as<AssetRef<AnimSource>>();

        for (const YAML::Node& saved : data[StrKey::States])
            AddState(saved[StrKey::Name].as<std::string>(), saved[StrKey::Sequence].as<std::string>(), saved[StrKey::PlayRate].as<float>(1.0f));

        if (data[StrKey::EntryState])
            SetEntryState(data[StrKey::EntryState].as<std::string>());

        for (const YAML::Node& saved : data[StrKey::Transitions]) {
            AnimTransition& transition = AddTransition(saved[StrKey::From].as<std::string>(), saved[StrKey::To].as<std::string>());
            if (transition.From == NoState || transition.To == NoState)
                return false;

            for (const YAML::Node& savedCondition : saved[StrKey::Conditions]) {
                if (!LoadCondition(savedCondition, transition.Conditions.emplace_back()))
                    return false;
            }
        }

        return m_EntryState != NoState;
    }
}
