#include <player.h>

using namespace Thane;

namespace Player {
    namespace StateMachineNames {
        constexpr char Player[] = "Player";
    }

    namespace Shapes {
        constexpr char Feet[] = "Feet";
    }

    namespace Parameters {
        constexpr char Speed[] = "Speed";
    }

    namespace Notifies {
        constexpr char Step[] = "Step";
    }

    void Movement::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        movement.Direction = Actions::GetAxis2D(StrKey::Move);
        movement.Speed = movement.Direction.Magnitude();

        GetComponent<MoverComponent2D>().Velocity = movement.Direction * m_WalkSpeed;
    }

    void Animation::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->SetFloat(Parameters::Speed, movement.Speed);
        animator.Animator->SetFacing(movement.Direction);
    }

    void Footsteps::OnCreate() {
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->OnNotify = [this](const std::string& name) {
            if (name == Notifies::Step)
                LOG_INF("[FourWilds] Step %u\n", ++m_Steps);
        };
    }

    void Attack::OnEvent(const Triggered<StrKey::Attack>& action) {
        LOG_INF("[FourWilds] Attack\n");
    }

    EPlayer::EPlayer(Thane::Entity entity) : Entity(entity) {
        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(StateMachineNames::Player));
        AddComponent<MovementInfo>();

        AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.095f, 0.1f }, { 0.095f, 0.1f }, 0.125f), CollisionTags::Body, Shapes::Feet });
        AddComponent<MoverComponent2D>();

        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>()
            .Bind<Attack>();
    }
}
