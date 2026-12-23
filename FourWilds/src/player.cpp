#include <player.h>

using namespace Thane;

namespace Player {
    namespace Animations {
        constexpr char Idle[] = "Idle";
        constexpr char Walk[] = "Walk";
    }

    namespace Parameters {
        constexpr char Speed[] = "Speed";
    }

    namespace Notifies {
        constexpr char Step[] = "Step";
    }

    namespace ArtFolders {
        constexpr char Character[] = "textures/MC/";

        constexpr char South[]     = "/south";
        constexpr char North[]     = "/north";
        constexpr char West[]      = "/west";
    }

    // There is no art facing east, so it mirrors west
    static void AddFacings(const Ref<AnimSequence>& sequence, const std::string& animation, float framesPerSecond) {
        std::string folder = FourWilds::AssetPath(ArtFolders::Character) + animation;
        Ref<Flipbook> west = Flipbook::FromFolder(folder + ArtFolders::West, framesPerSecond);

        sequence->SetDirection(Direction::South, Flipbook::FromFolder(folder + ArtFolders::South, framesPerSecond));
        sequence->SetDirection(Direction::North, Flipbook::FromFolder(folder + ArtFolders::North, framesPerSecond));
        sequence->SetDirection(Direction::West, west);
        sequence->SetDirection(Direction::East, west, true);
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
        AddComponent<SpriteAnimatorComponent>(BuildPlayerAnimations());
        AddComponent<MovementInfo>();
        AddComponent<NativeScriptComponent>()
            .Bind<Movement>()
            .Bind<Animation>()
            .Bind<Footsteps>();
    }

    Ref<AnimStateMachine> EPlayer::BuildPlayerAnimations() {
        Ref<AnimSource> source = CreateRef<AnimSource>();

        Ref<AnimSequence> idle = source->AddSequence(Animations::Idle, 4);
        AddFacings(idle, Animations::Idle, 5.0f);

        Ref<AnimSequence> walk = source->AddSequence(Animations::Walk, 4);
        AddFacings(walk, Animations::Walk, 10.0f);
        walk->AddNotify(1, Notifies::Step);
        walk->AddNotify(4, Notifies::Step);

        Ref<AnimStateMachine> stateMachine = CreateRef<AnimStateMachine>(source);
        stateMachine->AddState(Animations::Idle, Animations::Idle);
        stateMachine->AddState(Animations::Walk, Animations::Walk);
        stateMachine->AddTransition(Animations::Idle, Animations::Walk).When(Parameters::Speed, AnimCompare::Greater, 0.1f);
        stateMachine->AddTransition(Animations::Walk, Animations::Idle).When(Parameters::Speed, AnimCompare::LessEqual, 0.1f);

        return stateMachine;
    }
}