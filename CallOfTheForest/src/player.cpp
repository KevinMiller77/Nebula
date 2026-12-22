#include <player.h>

using namespace Nebula;

namespace Player {
    void Movement::OnUpdate(float ts)
    {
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
        animator.Animator->SetFloat("Speed", movement.Speed);
        animator.Animator->SetFacing(movement.Direction);
    }

    void Footsteps::OnCreate() {
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->OnNotify = [this](const std::string& name) {
            if (name == "Step")
                LOG_INF("[CotF] Step %u\n", ++m_Steps);
        };
    }

    EPlayer::EPlayer(Nebula::Entity entity) : Entity(entity) {
        GetComponent<TransformComponent>().Scale = { MCScale, MCScale, 1.0f };

        AddComponent<SpriteRendererComponent>();
        AddComponent<SpriteAnimatorComponent>(BuildPlayerAnimations());
        AddComponent<MovementInfo>();
        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>();
    }

    Ref<AnimStateMachine> EPlayer::BuildPlayerAnimations()
    {
        std::string mc = std::string(COTF_ASSET_DIR) + "/" + "textures/MC/";
        Ref<AnimSource> source = CreateRef<AnimSource>();

        Ref<AnimSequence> idle = source->AddSequence("Idle", 4);
        Ref<Flipbook> idleWest = Flipbook::FromFolder(mc + "Idle/west", 5.0f);
        idle->SetDirection(Direction::South, Flipbook::FromFolder(mc + "Idle/south", 5.0f));
        idle->SetDirection(Direction::North, Flipbook::FromFolder(mc + "Idle/north", 5.0f));
        idle->SetDirection(Direction::West, idleWest);
        idle->SetDirection(Direction::East, idleWest, true);

        Ref<AnimSequence> walk = source->AddSequence("Walk", 4);
        Ref<Flipbook> walkWest = Flipbook::FromFolder(mc + "Walk/west", 10.0f);
        walk->SetDirection(Direction::South, Flipbook::FromFolder(mc + "Walk/south", 10.0f));
        walk->SetDirection(Direction::North, Flipbook::FromFolder(mc + "Walk/north", 10.0f));
        walk->SetDirection(Direction::West, walkWest);
        walk->SetDirection(Direction::East, walkWest, true);
        walk->AddNotify(1, "Step");
        walk->AddNotify(4, "Step");

        Ref<AnimStateMachine> stateMachine = CreateRef<AnimStateMachine>(source);
        stateMachine->AddState("Idle", "Idle");
        stateMachine->AddState("Walk", "Walk");
        stateMachine->AddTransition("Idle", "Walk").When("Speed", AnimCompare::Greater, 0.1f);
        stateMachine->AddTransition("Walk", "Idle").When("Speed", AnimCompare::LessEqual, 0.1f);

        return stateMachine;
    }
}