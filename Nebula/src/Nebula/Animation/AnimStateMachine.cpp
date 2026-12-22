#include "AnimStateMachine.h"

#include <Utils/Logging.h>

namespace Nebula {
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
        return AddState(name, m_Source ? m_Source->GetSequence(sequenceName) : nullptr, playRate);
    }

    uint32_t AnimStateMachine::AddState(const std::string& name, const Ref<AnimSequence>& sequence, float playRate) {
        m_States.push_back({ name, sequence, playRate });

        return (uint32_t)m_States.size() - 1;
    }

    AnimTransition& AnimStateMachine::AddTransition(const std::string& from, const std::string& to) {
        AnimTransition transition;
        transition.From = from == "*" ? AnyState : FindState(from);
        transition.To = FindState(to);

        if (transition.To == NoState || (from != "*" && transition.From == NoState))
            LOG_ERR("[AnimStateMachine] Transition %s -> %s names a missing state\n", from.c_str(), to.c_str());

        m_Transitions.push_back(transition);

        return m_Transitions.back();
    }

    uint32_t AnimStateMachine::FindState(const std::string& name) const {
        for (uint32_t i = 0; i < m_States.size(); i++) {
            if (m_States[i].Name == name)
                return i;
        }

        return NoState;
    }
}
