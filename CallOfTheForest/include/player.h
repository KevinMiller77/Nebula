#pragma once

#include <cotf_common.h>

namespace Player {
    // The MC's art is 80x80 per frame; a tile is 32 px and one world unit
    constexpr float MCScale = 80.0f / 32.0f;

    // Data components
    struct MovementInfo
    {
        Nebula::Vec2f Direction = { 0.0f, 0.0f };
        float Speed = 0.0f;
    };

    // Script components
    class Movement : public Nebula::ScriptableEntity
    { 
    protected: 
        void OnUpdate(float ts) override; 

    private: 
        float m_WalkSpeed = 3.5f;
    };
    
    class Animation : public Nebula::ScriptableEntity
    { 
    protected: 
        void OnUpdate(float ts) override; 
    };
    
    class Footsteps : public Nebula::ScriptableEntity
    {
    protected: 
        void OnCreate() override;

    private: 
        uint32_t m_Steps = 0;
    };

    struct EPlayer : Nebula::Entity
    {
        EPlayer() = default;
        EPlayer(Nebula::Entity entity);

    private:
        static Ref<Nebula::AnimStateMachine> BuildPlayerAnimations();
    };
}
