#include "AnimInstance.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <Debugging/Instrumentor.h>
#include <Utils/Logging.h>

namespace Thane {
    AnimInstance::AnimInstance(const AssetRef<AnimStateMachine>& stateMachine)
        : m_StateMachine(stateMachine) {
        if (m_StateMachine.Get() && m_StateMachine.Get()->GetStateCount() > 0)
            EnterState(m_StateMachine.Get()->GetEntryState());
    }

    float AnimInstance::GetFloat(const std::string& name) const {
        auto it = m_Floats.find(name);

        return it == m_Floats.end() ? 0.0f : it->second;
    }

    bool AnimInstance::GetBool(const std::string& name) const {
        auto it = m_Bools.find(name);

        return it != m_Bools.end() && it->second;
    }

    void AnimInstance::SetFacing(const Vec2f& direction) {
        if (direction.X == 0.0f && direction.Y == 0.0f)
            return;

        m_FacingAngle = Direction::FromVector(direction);
    }

    void AnimInstance::JumpToState(const std::string& name) {
        const Ref<AnimStateMachine>& machine = m_StateMachine.Get();
        uint32_t state = machine ? machine->FindState(name) : AnimStateMachine::NoState;
        if (state == AnimStateMachine::NoState) {
            LOG_ERR("[AnimInstance] No state named %s\n", name.c_str());
            return;
        }

        EnterState(state);
    }

    void AnimInstance::PlayOverride(const Ref<AnimSequence>& sequence, float playRate) {
        m_Override = sequence;
        m_OverrideRate = playRate;
        m_OverrideTime = 0.0f;

        if (m_Override)
            CollectNotifies(*m_Override, -1.0f, 0.0f);
    }

    void AnimInstance::EnterState(uint32_t state) {
        m_State = state;
        m_StateTime = 0.0f;

        const AnimSequence* sequence = GetActiveSequence();
        if (sequence && !m_Override)
            CollectNotifies(*sequence, -1.0f, 0.0f);
    }

    bool AnimInstance::ConditionHolds(const AnimCondition& condition) const {
        switch (condition.Type) {
            case AnimCondition::Kind::Bool:
                return GetBool(condition.Param) == condition.BoolValue;
            case AnimCondition::Kind::Trigger:
                return m_Triggers.count(condition.Param) > 0;
            case AnimCondition::Kind::SequenceEnded: {
                const AnimSequence* sequence = m_StateMachine.Get()->GetState(m_State).Sequence.get();
                return !sequence || m_StateTime >= sequence->GetLength(m_FacingAngle);
            }
            case AnimCondition::Kind::Float: {
                float value = GetFloat(condition.Param);
                switch (condition.Op) {
                    case AnimCompare::Greater:      return value > condition.Value;
                    case AnimCompare::GreaterEqual: return value >= condition.Value;
                    case AnimCompare::Less:         return value < condition.Value;
                    case AnimCompare::LessEqual:    return value <= condition.Value;
                    case AnimCompare::Equal:        return value == condition.Value;
                    case AnimCompare::NotEqual:     return value != condition.Value;
                }
            }
        }

        return false;
    }

    void AnimInstance::EvaluateTransitions() {
        for (const AnimTransition& transition : m_StateMachine.Get()->GetTransitions()) {
            bool fromHere = transition.From == m_State
                || (transition.From == AnimStateMachine::AnyState && transition.To != m_State);
            if (!fromHere || transition.To == AnimStateMachine::NoState)
                continue;

            bool allHold = true;
            for (const AnimCondition& condition : transition.Conditions)
                allHold = allHold && ConditionHolds(condition);

            if (!allHold)
                continue;

            for (const AnimCondition& condition : transition.Conditions) {
                if (condition.Type == AnimCondition::Kind::Trigger)
                    m_Triggers.erase(condition.Param);
            }

            EnterState(transition.To);
            return;
        }
    }

    void AnimInstance::CollectNotifies(const AnimSequence& sequence, float previousTime, float time) {
        if (sequence.GetNotifies().empty())
            return;

        const Ref<Flipbook>& book = sequence.GetFlipbook(m_FacingAngle);
        if (!book || book->GetFrameCount() == 0)
            return;

        int64_t firstTick = previousTime < 0.0f ? 0 : sequence.GetTickAt(previousTime) + 1;
        int64_t lastTick = sequence.GetTickAt(time);

        int64_t ticksPerLoop = book->GetTickCount();
        if (!sequence.IsLooping())
            lastTick = std::min(lastTick, ticksPerLoop - 1);
        else if (lastTick - firstTick >= ticksPerLoop)
            firstTick = lastTick - ticksPerLoop + 1;

        int64_t previousFrame = firstTick == 0 ? -1 : (int64_t)book->GetFrameIndexAt(firstTick - 1, sequence.IsLooping());
        for (int64_t tick = firstTick; tick <= lastTick; tick++) {
            int64_t frame = (int64_t)book->GetFrameIndexAt(tick, sequence.IsLooping());
            if (frame == previousFrame)
                continue;

            for (const AnimNotify& notify : sequence.GetNotifies()) {
                if ((int64_t)notify.Frame == frame)
                    m_ReachedNotifies.push_back(notify.Name);
            }

            previousFrame = frame;
        }
    }

    void AnimInstance::Update(float ts) {
        THN_PROFILE_FUNCTION();
        if (!m_StateMachine.Get() || m_State == AnimStateMachine::NoState)
            return;

        if (m_Override) {
            float previous = m_OverrideTime;
            m_OverrideTime += ts * PlayRate * m_OverrideRate;
            CollectNotifies(*m_Override, previous, m_OverrideTime);

            if (m_OverrideTime >= m_Override->GetLength(m_FacingAngle))
                m_Override = nullptr;
        }

        EvaluateTransitions();

        float previous = m_StateTime;
        m_StateTime += ts * PlayRate * m_StateMachine.Get()->GetState(m_State).PlayRate;

        const AnimSequence* sequence = m_StateMachine.Get()->GetState(m_State).Sequence.get();
        if (sequence && !m_Override)
            CollectNotifies(*sequence, previous, m_StateTime);

        m_Triggers.clear();
    }

    std::vector<std::string> AnimInstance::TakeReachedNotifies() {
        return std::exchange(m_ReachedNotifies, {});
    }

    const AnimSequence* AnimInstance::GetActiveSequence() const {
        if (m_Override)
            return m_Override.get();

        if (m_State == AnimStateMachine::NoState)
            return nullptr;

        return m_StateMachine.Get()->GetState(m_State).Sequence.get();
    }

    const Flipbook* AnimInstance::GetActiveFlipbook(uint32_t& frame) const {
        const AnimSequence* sequence = GetActiveSequence();
        if (!sequence)
            return nullptr;

        const Ref<Flipbook>& book = sequence->GetFlipbook(m_FacingAngle);
        if (!book || book->GetFrameCount() == 0)
            return nullptr;

        float time = m_Override ? m_OverrideTime : m_StateTime;
        frame = book->GetFrameIndexAt(sequence->GetTickAt(time), sequence->IsLooping() && !m_Override);

        return book.get();
    }

    Ref<Sprite> AnimInstance::GetSprite() const {
        uint32_t frame = 0;
        const Flipbook* book = GetActiveFlipbook(frame);

        return book ? book->GetSprite(frame) : nullptr;
    }

    Ref<Texture2D> AnimInstance::GetTexture() const {
        uint32_t frame = 0;
        const Flipbook* book = GetActiveFlipbook(frame);

        return book ? book->GetTexture(frame) : nullptr;
    }

    bool AnimInstance::IsFlippedX() const {
        const AnimSequence* sequence = GetActiveSequence();
        if (!sequence)
            return false;

        bool flipX = false;
        sequence->GetFlipbook(m_FacingAngle, &flipX);

        return flipX;
    }

    const std::string& AnimInstance::GetStateName() const {
        static const std::string s_None;
        if (m_State == AnimStateMachine::NoState)
            return s_None;

        return m_StateMachine.Get()->GetState(m_State).Name;
    }
}
