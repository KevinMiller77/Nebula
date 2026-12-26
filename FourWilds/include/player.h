#pragma once

#include <action_names.h>
#include <fourwilds_common.h>

namespace Player {
    // Data components
    struct MovementInfo {
        Thane::Vec2f Direction = { 0.0f, 0.0f };
        float Speed = 0.0f;

        Unsaved( Direction, Speed );
    };

    // Script components
    class Movement : public Thane::NativeScript {
    protected:
        void OnUpdate(float ts) override;

    private:
        float m_WalkSpeed = 3.5f;
    };

    class Animation : public Thane::NativeScript {
    protected:
        void OnUpdate(float ts) override;
    };

    class Footsteps : public Thane::NativeScript {
    protected:
        void OnNotify(const std::string& name) override;

    private:
        uint32_t m_Steps = 0;
    };

    class Attack : public Thane::NativeScript, public Thane::TriggeredListener<Str::Attack> {
    protected:
        void OnEvent(const Thane::Triggered<Str::Attack>& action) override;
    };

    class Hands : public Thane::NativeScript, public Thane::TriggeredListener<Str::Interact> {
    public:
        static constexpr float ReachRadius = 1.0f;

    protected:
        void OnEvent(const Thane::Triggered<Str::Interact>& action) override;
    };

    struct EPlayer : Thane::Entity {
        EPlayer() = default;
        EPlayer(Thane::Entity entity);
    };
}
