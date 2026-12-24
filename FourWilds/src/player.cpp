#include <player.h>

using namespace Thane;

StrKey( Player );
StrKey( Feet   );
StrKey( Speed  );
StrKey( Step   );

namespace Player {
    void Movement::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        movement.Direction = Actions::GetAxis2D(StrKey::Move);
        movement.Speed = movement.Direction.Magnitude();

        GetComponent<MoverComponent2D>().Velocity = movement.Direction * m_WalkSpeed;
    }

    void Animation::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->SetFloat(StrKey::Speed, movement.Speed);
        animator.Animator->SetFacing(movement.Direction);
    }

    void Footsteps::OnCreate() {
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->OnNotify = [this](const std::string& name) {
            if (name == StrKey::Step)
                LOG_INF("[FourWilds] Step %u\n", ++m_Steps);
        };
    }

    void Attack::OnEvent(const Triggered<StrKey::Attack>& action) {
        LOG_INF("[FourWilds] Attack\n");
    }

    EPlayer::EPlayer(Thane::Entity entity) : Entity(entity) {
        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(StrKey::Player));
        AddComponent<MovementInfo>();

        AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.095f, 0.1f }, { 0.095f, 0.1f }, 0.125f), CollisionTags::Body, StrKey::Feet });
        AddComponent<MoverComponent2D>();

        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>()
            .Bind<Attack>();
    }
}
