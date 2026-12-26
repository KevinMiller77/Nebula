#include <player.h>

#include <chest.h>

using namespace Thane;

Str( Player );
Str( Feet   );
Str( Speed  );
Str( Step   );

namespace Player {
    void Movement::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        movement.Direction = Actions::GetAxis2D(Str::Move);
        movement.Speed = movement.Direction.Magnitude();

        GetComponent<MoverComponent2D>().Velocity = movement.Direction * m_WalkSpeed;
    }

    void Animation::OnUpdate(float ts) {
        auto& movement = GetComponent<MovementInfo>();
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->SetFloat(Str::Speed, movement.Speed);
        animator.Animator->SetFacing(movement.Direction);
    }

    void Footsteps::OnNotify(const std::string& name) {
        if (name == Str::Step)
            LOG_INF("[FourWilds] Step %u\n", ++m_Steps);
    }

    void Attack::OnEvent(const Triggered<Str::Attack>& action) {
        LOG_INF("[FourWilds] Attack\n");
    }

    void Hands::OnEvent(const Triggered<Str::Interact>& action) {
        Vec3f position = GetEntity().GetWorldTransform().Translation;
        Entity chest = GetScene()->GetPhysics().FindNearest<Chest::Lid>(CollisionShape2D::Circle({ 0.0f, 0.0f }, ReachRadius), { position.X, position.Y }, { CollisionTags::Solid });
        if (chest)
            chest.GetScript<Chest::Lid>()->Open();
    }

    EPlayer::EPlayer(Thane::Entity entity) : Entity(entity) {
        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(Str::Player));
        AddComponent<MovementInfo>();

        AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.095f, 0.1f }, { 0.095f, 0.1f }, 0.125f), CollisionTags::Body, Str::Feet });
        AddComponent<MoverComponent2D>();

        AddComponent<PersistentComponent>().Reach = Reach::EveryScene;

        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>()
            .Bind<Attack>()
            .Bind<Hands>();
    }
}
