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
        Vec2f input = { 0.0f, 0.0f };
        if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left))  input.X -= 1.0f;
        if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) input.X += 1.0f;
        if (Input::IsKeyPressed(KeyCode::S) || Input::IsKeyPressed(KeyCode::Down))  input.Y -= 1.0f;
        if (Input::IsKeyPressed(KeyCode::W) || Input::IsKeyPressed(KeyCode::Up))    input.Y += 1.0f;

        float length = std::sqrt(input.X * input.X + input.Y * input.Y);
        if (length > 0.0f)
            input = { input.X / length, input.Y / length };

        GetComponent<MoverComponent2D>().Velocity = input * m_WalkSpeed;

        auto& movement = GetComponent<MovementInfo>();
        movement.Direction = input;
        movement.Speed = length;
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

    EPlayer::EPlayer(Thane::Entity entity) : Entity(entity) {
        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(StateMachineNames::Player));
        AddComponent<MovementInfo>();

        AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Capsule({ -0.095f, 0.1f }, { 0.095f, 0.1f }, 0.125f), CollisionTags::Body, Shapes::Feet });
        AddComponent<MoverComponent2D>();

        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>();
    }
}
