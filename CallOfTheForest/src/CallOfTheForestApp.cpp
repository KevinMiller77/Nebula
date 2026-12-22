#include <Nebula.h>

using namespace Nebula;

static std::string AssetPath(const std::string& relative)
{
    return std::string(COTF_ASSET_DIR) + "/" + relative;
}

// The MC's art is 80x80 per frame; a tile is 32 px and one world unit
constexpr float MCScale = 80.0f / 32.0f;

struct MovementComponent
{
    Vec2f Direction = { 0.0f, 0.0f };
    float Speed = 0.0f;
};

class PlayerMovement : public ScriptableEntity
{
protected:
    void OnUpdate(float ts) override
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

        auto& movement = GetComponent<MovementComponent>();
        movement.Direction = input;
        movement.Speed = length;
    }

private:
    float m_WalkSpeed = 3.5f;
};

class PlayerAnimation : public ScriptableEntity
{
protected:
    void OnUpdate(float ts) override
    {
        auto& movement = GetComponent<MovementComponent>();
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->SetFloat("Speed", movement.Speed);
        animator.Animator->SetFacing(movement.Direction);
    }
};

class Footsteps : public ScriptableEntity
{
protected:
    void OnCreate() override
    {
        auto& animator = GetComponent<SpriteAnimatorComponent>();
        animator.Animator->OnNotify = [this](const std::string& name) {
            if (name == "Step")
                LOG_INF("[CotF] Step %u\n", ++m_Steps);
        };
    }

private:
    uint32_t m_Steps = 0;
};

class GameLayer : public Layer
{
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override
    {
        RenderPassSpecification passSpec;
        passSpec.ClearColor = { 0.1f, 0.14f, 0.1f, 1.0f };
        m_Scene = CreateRef<Scene>(passSpec);

        m_Camera = m_Scene->CreateEntity("Camera");
        m_Camera.AddComponent<RootEntityComponent>();
        auto& cc = m_Camera.AddComponent<CameraComponent>();
        cc.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        cc.Camera.SetOrthographic(11.25f, -1.0f, 1.0f);

        m_Tiles = CreateRef<TileSet>(AssetPath("textures/Tileset.png"), 32, 32);

        m_Sway = Material::Create(Shader::Create(AssetPath("shaders/Sway") + Shader::FileExtension()));
        m_Sway->Set("Strength", 0.05f);
        m_Sway->Set("Speed", 1.8f);

        // Draw order is creation order: ground, trees, player
        BuildMap();

        AddSprite("Pine", { -12.0f, 6.5f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -10.5f, 7.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -13.0f, -5.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 11.0f, 6.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 12.5f, 5.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 10.0f, -6.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -4.0f, -7.0f }, 2.0f, Tile(2, 4), m_Sway);

        m_Player = m_Scene->CreateEntity("Player");
        m_Player.AddComponent<RootEntityComponent>();
        m_Player.GetComponent<TransformComponent>().Scale = { MCScale, MCScale, 1.0f };
        m_Player.AddComponent<SpriteRendererComponent>();
        m_Player.AddComponent<SpriteAnimatorComponent>(BuildPlayerAnimations());
        m_Player.AddComponent<MovementComponent>();
        m_Player.AddComponent<NativeScriptComponent>()
            .Bind<PlayerMovement>()
            .Bind<PlayerAnimation>()
            .Bind<Footsteps>();

        m_Scene->OnPlay();
    }

    void OnDetach() override
    {
        m_Scene->OnStop();
    }

    void OnUpdate(float ts) override
    {
        Ref<Window> window = Application::Get()->GetWindow();
        uint32_t width = window->GetWidth();
        uint32_t height = window->GetHeight();
        if (width > 0 && height > 0 && (width != m_ViewportWidth || height != m_ViewportHeight))
        {
            m_ViewportWidth = width;
            m_ViewportHeight = height;
            m_Scene->OnViewportResize(width, height);
        }

        m_Time += ts;
        m_Sway->Set("Time", m_Time);

        Vec3f playerPosition = m_Player.GetComponent<TransformComponent>().Translation;
        m_Camera.GetComponent<TransformComponent>().Translation = { playerPosition.X, playerPosition.Y, 0.0f };

        m_Scene->OnUpdateRuntime(ts);
    }

private:
    Ref<AnimStateMachine> BuildPlayerAnimations()
    {
        std::string mc = AssetPath("textures/MC/");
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

    void BuildMap()
    {
        constexpr uint32_t width = 32;
        constexpr uint32_t height = 20;

        Entity mapEntity = m_Scene->CreateEntity("Map");
        mapEntity.AddComponent<RootEntityComponent>();
        mapEntity.GetComponent<TransformComponent>().Translation = { -(float)width / 2.0f, (float)height / 2.0f, 0.0f };

        auto& map = mapEntity.AddComponent<TileMapComponent>(m_Tiles, width, height);
        map.AddLayer("Ground", TileIndex(0, 0));
        map.AddLayer("Decor");

        // Fixed seed so the meadow looks the same every run
        uint32_t seed = 1337;
        auto random = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 16) % 100; };
        for (uint32_t y = 0; y < height; y++)
        {
            for (uint32_t x = 0; x < width; x++)
            {
                uint32_t roll = random();
                if (roll < 8)       map.SetTile(0, x, y, TileIndex(1, 0));
                else if (roll < 16) map.SetTile(0, x, y, TileIndex(2, 0));
                else if (roll < 20) map.SetTile(0, x, y, TileIndex(3, 0));
            }
        }

        map.Fill(0, 0, 10, width, 2, TileIndex(6, 0));
        map.Fill(0, 15, 0, 2, height, TileIndex(6, 0));
        map.Fill(0, 20, 2, 6, 4, TileIndex(1, 2));
        map.Fill(0, 5, 14, 5, 3, TileIndex(4, 0));

        for (uint32_t x = 4; x < 12; x++)
            map.SetTile(1, x, 8, TileIndex(x % 2, 5));
        map.SetTile(1, 13, 8, TileIndex(3, 5));
        map.SetTile(1, 18, 7, TileIndex(4, 5));
        map.SetTile(1, 6, 15, TileIndex(2, 6));
        map.SetTile(1, 9, 14, TileIndex(5, 5));
        map.SetTile(1, 9, 15, TileIndex(6, 5));
        map.SetTile(1, 5, 14, TileIndex(7, 5));
        map.SetTile(1, 19, 13, TileIndex(3, 4));
        map.SetTile(1, 22, 13, TileIndex(4, 4));
        map.SetTile(1, 26, 7, TileIndex(5, 4));
        map.SetTile(1, 27, 15, TileIndex(7, 4));
        map.SetTile(1, 2, 3, TileIndex(6, 4));
        map.SetTile(1, 18, 16, TileIndex(0, 6));
        map.SetTile(1, 13, 12, TileIndex(3, 6));
        map.SetTile(1, 18, 12, TileIndex(3, 6));
    }

    uint32_t TileIndex(uint32_t column, uint32_t row) { return m_Tiles->Index(column, row); }
    Ref<Texture2D> Tile(uint32_t column, uint32_t row) { return m_Tiles->GetTile(column, row); }

    void AddSprite(const std::string& name, const Vec2f& position, float size, const Ref<Texture2D>& texture,
                   const Ref<Material>& material = nullptr)
    {
        Entity entity = m_Scene->CreateEntity(name);
        entity.AddComponent<RootEntityComponent>();

        auto& transform = entity.GetComponent<TransformComponent>();
        transform.Translation = { position.X, position.Y, 0.0f };
        transform.Scale = { size, size, 1.0f };

        auto& sprite = entity.AddComponent<SpriteRendererComponent>();
        sprite.Texture = texture;
        sprite.Material = material;
    }

    Ref<Scene> m_Scene;
    Entity m_Camera;
    Entity m_Player;
    Ref<TileSet> m_Tiles;
    Ref<Material> m_Sway;
    float m_Time = 0.0f;
    uint32_t m_ViewportWidth = 0;
    uint32_t m_ViewportHeight = 0;
};

class CallOfTheForest : public Application
{
public:
    CallOfTheForest() : Application(this, WindowInfo("Call of the Forest", 1280, 720))
    {
        PushLayer(CreateRef<GameLayer>());
    }
};

Nebula::Application* CreateApplication()
{
    return new CallOfTheForest();
}
