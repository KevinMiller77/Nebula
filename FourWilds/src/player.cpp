#include <player.h>

using namespace Thane;

namespace Player {
    namespace StateMachineNames {
        constexpr char Player[] = "Player";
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

        auto& transform = GetComponent<TransformComponent>();
        transform.Translation.X += input.X * m_WalkSpeed * ts;
        transform.Translation.Y += input.Y * m_WalkSpeed * ts;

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
        GetComponent<TransformComponent>().Scale = { MCScale, MCScale, 1.0f };

        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(StateMachineNames::Player));
        AddComponent<MovementInfo>();
        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>();
    }
}
