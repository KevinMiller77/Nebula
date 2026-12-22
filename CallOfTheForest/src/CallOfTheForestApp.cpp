#include <Nebula.h>

using namespace Nebula;

static std::string AssetPath(const std::string& relative)
{
    return std::string(COTF_ASSET_DIR) + "/" + relative;
}

class PlayerController : public ScriptableEntity
{
protected:
    void OnUpdate(float ts) override
    {
        auto& transform = GetComponent<TransformComponent>();

        float move = 0.0f;
        if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left))  move -= 1.0f;
        if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) move += 1.0f;
        transform.Translation.X += move * m_RunSpeed * ts;

        bool grounded = transform.Translation.Y <= m_GroundY;
        if (grounded && Input::IsKeyPressed(KeyCode::Space))
            m_VelocityY = m_JumpSpeed;

        m_VelocityY -= m_Gravity * ts;
        transform.Translation.Y += m_VelocityY * ts;

        if (transform.Translation.Y < m_GroundY)
        {
            transform.Translation.Y = m_GroundY;
            m_VelocityY = 0.0f;
        }
    }

private:
    float m_RunSpeed = 6.0f;
    float m_JumpSpeed = 9.0f;
    float m_Gravity = 25.0f;
    float m_GroundY = -2.5f;
    float m_VelocityY = 0.0f;
};

class GameLayer : public Layer
{
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override
    {
        RenderPassSpecification passSpec;
        passSpec.ClearColor = { 0.53f, 0.75f, 0.92f, 1.0f };
        m_Scene = CreateRef<Scene>(passSpec);

        Entity camera = m_Scene->CreateEntity("Camera");
        camera.AddComponent<RootEntityComponent>();
        auto& cc = camera.AddComponent<CameraComponent>();
        cc.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        cc.Camera.SetOrthographic(8.0f, -1.0f, 1.0f);
        camera.GetComponent<TransformComponent>().Translation = { 0.0f, -1.0f, 0.0f };

        m_Tiles = CreateRef<TileMap>(AssetPath("textures/Tileset.png"), 32, 32);

        m_Sway = Material::Create(Shader::Create(AssetPath("shaders/Sway") + Shader::FileExtension()));
        m_Sway->Set("Strength", 0.08f);
        m_Sway->Set("Speed", 1.8f);

        // Sprites draw in the order they are created: far trees, ground, props, player
        Vec4f farTint = { 0.35f, 0.5f, 0.55f, 1.0f };
        for (float x = -11.0f; x <= 11.0f; x += 1.6f)
            AddSprite("Far Pine", { x, -2.0f }, 2.0f, Tile(2, 4), farTint, m_Sway);

        for (float x = -12.0f; x <= 12.0f; x += 1.0f)
        {
            AddSprite("Grass", { x, -3.5f }, 1.0f, Tile(0, 1));
            AddSprite("Dirt", { x, -4.5f }, 1.0f, Tile(4, 0));
        }

        AddSprite("Pine", { -6.6f, -2.0f }, 2.0f, Tile(2, 4), Vec4f(1.0f), m_Sway);
        AddSprite("Hay", { -5.2f, -2.5f }, 1.0f, Tile(7, 5));
        AddSprite("Fence", { -4.2f, -2.5f }, 1.0f, Tile(0, 5));
        AddSprite("Fence", { -3.2f, -2.5f }, 1.0f, Tile(1, 5));
        AddSprite("Sign", { -2.0f, -2.5f }, 1.0f, Tile(3, 5));
        AddSprite("Bush", { -0.9f, -2.5f }, 1.0f, Tile(3, 4), Vec4f(1.0f), m_Sway);
        AddSprite("Campfire", { 1.6f, -2.5f }, 1.0f, Tile(2, 6));
        AddSprite("Barrel", { 2.7f, -2.5f }, 1.0f, Tile(5, 5));
        AddSprite("Crate", { 3.6f, -2.5f }, 1.0f, Tile(6, 5));
        AddSprite("Bush", { 4.6f, -2.5f }, 1.0f, Tile(4, 4), Vec4f(1.0f), m_Sway);
        AddSprite("Well", { 5.6f, -2.5f }, 1.0f, Tile(4, 5));
        AddSprite("Pine", { 6.8f, -2.0f }, 2.0f, Tile(2, 4), Vec4f(1.0f), m_Sway);

        Entity player = m_Scene->CreateEntity("Player");
        player.AddComponent<RootEntityComponent>();
        player.GetComponent<TransformComponent>().Translation = { 0.0f, -2.5f, 0.0f };
        player.AddComponent<SpriteRendererComponent>().Color = { 0.85f, 0.55f, 0.2f, 1.0f };
        player.AddComponent<NativeScriptComponent>().Bind<PlayerController>();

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

        m_Scene->OnUpdateRuntime(ts);
    }

private:
    // Rows count from the top of the PNG; the texture is flipped on load
    Ref<Texture2D> Tile(int column, int row)
    {
        return m_Tiles->GetTileAt(column, 7 - row);
    }

    void AddSprite(const std::string& name, const Vec2f& position, float size, const Ref<Texture2D>& texture,
                   const Vec4f& tint = Vec4f(1.0f), const Ref<Material>& material = nullptr)
    {
        Entity entity = m_Scene->CreateEntity(name);
        entity.AddComponent<RootEntityComponent>();

        auto& transform = entity.GetComponent<TransformComponent>();
        transform.Translation = { position.X, position.Y, 0.0f };
        transform.Scale = { size, size, 1.0f };

        auto& sprite = entity.AddComponent<SpriteRendererComponent>();
        sprite.Texture = texture;
        sprite.Color = tint;
        sprite.Material = material;
    }

    Ref<Scene> m_Scene;
    Ref<TileMap> m_Tiles;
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
