#pragma once

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include "AnimStateMachine.h"

namespace Thane {
    class AnimInstance {
    public:
        AnimInstance(const AssetRef<AnimStateMachine>& stateMachine);

        const AssetRef<AnimStateMachine>& GetStateMachine() const { return m_StateMachine; }

        void SetFloat(const std::string& name, float value) { m_Floats[name] = value; }
        void SetBool(const std::string& name, bool value) { m_Bools[name] = value; }
        void SetTrigger(const std::string& name) { m_Triggers.insert(name); }

        float GetFloat(const std::string& name) const;
        bool GetBool(const std::string& name) const;

        // A zero vector keeps the last facing
        void SetFacing(const Vec2f& direction);
        void SetFacingAngle(float angle) { m_FacingAngle = angle; }
        float GetFacingAngle() const { return m_FacingAngle; }

        void JumpToState(const std::string& name);
        void PlayOverride(const Ref<AnimSequence>& sequence, float playRate = 1.0f);
        bool IsOverridePlaying() const { return m_Override != nullptr; }

        void Update(float ts);
        std::vector<std::string> TakeReachedNotifies();

        Ref<Sprite> GetSprite() const;
        Ref<Texture2D> GetTexture() const;
        bool IsFlippedX() const;
        const std::string& GetStateName() const;

        float PlayRate = 1.0f;

    private:
        bool ConditionHolds(const AnimCondition& condition) const;
        const AnimTransition* FindTransition() const;
        void FollowTransition(const AnimTransition& transition);
        void EnterState(uint32_t state);

        void CollectNotifies(const AnimSequence& sequence, float previousTime, float time, bool loops);

        const AnimSequence* GetActiveSequence() const;
        const Flipbook* GetActiveFlipbook(uint32_t& frame) const;

        AssetRef<AnimStateMachine> m_StateMachine;
        uint32_t m_State = AnimStateMachine::NoState;
        float m_StateTime = 0.0f;

        Ref<AnimSequence> m_Override;
        float m_OverrideRate = 1.0f;
        float m_OverrideTime = 0.0f;

        std::unordered_map<std::string, float> m_Floats;
        std::unordered_map<std::string, bool> m_Bools;
        std::unordered_set<std::string> m_Triggers;

        std::vector<std::string> m_ReachedNotifies;

        float m_FacingAngle = Direction::South;
    };
}
