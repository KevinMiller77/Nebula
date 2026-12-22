#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include "AnimSequence.h"

namespace Nebula {
    enum class AnimCompare { Greater, GreaterEqual, Less, LessEqual, Equal, NotEqual };

    struct AnimCondition {
        enum class Kind { Float, Bool, Trigger, SequenceEnded };

        Kind Type = Kind::Float;
        std::string Param;
        AnimCompare Op = AnimCompare::Greater;
        float Value = 0.0f;
        bool BoolValue = true;
    };

    // Taken when every condition holds
    struct AnimTransition {
        uint32_t From = 0;
        uint32_t To = 0;
        std::vector<AnimCondition> Conditions;

        AnimTransition& When(const std::string& param, AnimCompare op, float value);
        AnimTransition& WhenTrue(const std::string& param);
        AnimTransition& WhenFalse(const std::string& param);
        AnimTransition& OnTrigger(const std::string& param);
        AnimTransition& AfterSequenceEnds();
    };

    struct AnimState {
        std::string Name;
        Ref<AnimSequence> Sequence;
        float PlayRate = 1.0f;
    };

    // Shared description of states and transitions; each entity runs it through an AnimInstance
    class AnimStateMachine {
    public:
        static constexpr uint32_t AnyState = UINT32_MAX;
        static constexpr uint32_t NoState = UINT32_MAX;

        AnimStateMachine(const Ref<AnimSource>& source) : m_Source(source) {}

        // The first state added is the entry state
        uint32_t AddState(const std::string& name, const std::string& sequenceName, float playRate = 1.0f);
        uint32_t AddState(const std::string& name, const Ref<AnimSequence>& sequence, float playRate = 1.0f);
        // "*" as from means any state
        AnimTransition& AddTransition(const std::string& from, const std::string& to);

        void SetEntryState(const std::string& name) { m_EntryState = FindState(name); }
        uint32_t GetEntryState() const { return m_EntryState; }

        uint32_t FindState(const std::string& name) const;
        const AnimState& GetState(uint32_t index) const { return m_States[index]; }
        uint32_t GetStateCount() const { return (uint32_t)m_States.size(); }
        const std::vector<AnimTransition>& GetTransitions() const { return m_Transitions; }
        const Ref<AnimSource>& GetSource() const { return m_Source; }

    private:
        Ref<AnimSource> m_Source;
        std::vector<AnimState> m_States;
        std::vector<AnimTransition> m_Transitions;
        uint32_t m_EntryState = 0;
    };
}
