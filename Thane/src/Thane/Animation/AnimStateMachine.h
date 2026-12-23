#pragma once

#include <string>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include "AnimSource.h"

namespace Thane {
    enum class AnimCompare { Greater, GreaterEqual, Less, LessEqual, Equal, NotEqual };

    struct AnimCondition {
        enum class Kind { Float, Bool, Trigger, SequenceEnded };

        Kind Type = Kind::Float;
        std::string Param;

        AnimCompare Op = AnimCompare::Greater;
        float Value = 0.0f;

        bool BoolValue = true;
    };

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

        std::string SequenceName;
        Ref<AnimSequence> Sequence;

        float PlayRate = 1.0f;
    };

    class AnimStateMachine : public Asset {
    public:
        static constexpr const char* TypeName = "AnimStateMachine";
        const char* GetTypeName() const override { return TypeName; }

        static constexpr uint32_t NoState = UINT32_MAX;
        static constexpr uint32_t AnyState = UINT32_MAX - 1;

        AnimStateMachine(const Ref<AnimSource>& source = nullptr) : m_Source(source) {}

        // The first state added is the entry state
        uint32_t AddState(const std::string& name, const std::string& sequenceName, float playRate = 1.0f);
        // "*" as from means any state
        AnimTransition& AddTransition(const std::string& from, const std::string& to);

        void SetEntryState(const std::string& name);
        uint32_t GetEntryState() const { return m_EntryState; }

        uint32_t FindState(const std::string& name) const;
        const AnimState& GetState(uint32_t index) const { return m_States[index]; }
        uint32_t GetStateCount() const { return (uint32_t)m_States.size(); }

        const std::vector<AnimTransition>& GetTransitions() const { return m_Transitions; }
        const Ref<AnimSource>& GetSource() const { return m_Source.Get(); }

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        AssetRef<AnimSource> m_Source;

        std::vector<AnimState> m_States;
        std::vector<AnimTransition> m_Transitions;

        uint32_t m_EntryState = 0;
    };
}
