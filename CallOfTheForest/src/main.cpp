#include <cotf_common.h>
#include <player.h>

using namespace Nebula;
using CotF::AssetPath;

class GameLayer : public Layer {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        RenderPassSpecification passSpec;
        passSpec.ClearColor = { 0.1f, 0.14f, 0.1f, 1.0f };
        m_Scene = CreateRef<Scene>(passSpec);

        m_Camera = m_Scene->CreateEntity("Camera");

        auto& cc = m_Camera.AddComponent<CameraComponent>();
        cc.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        cc.Camera.SetOrthographic(11.25f, -1.0f, 1.0f);

        m_Tiles = CreateRef<TileSet>(AssetPath("textures/Tileset.png"), 32, 32);

        m_Sway = Material::Create(Shader::Create(AssetPath("shaders/Sway") + Shader::FileExtension()));
        m_Sway->Set("Strength", 0.05f);
        m_Sway->Set("Speed", 1.8f);

        BuildMap();

        AddSprite("Pine", { -12.0f, 6.5f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -10.5f, 7.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -13.0f, -5.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 11.0f, 6.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 12.5f, 5.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { 10.0f, -6.0f }, 2.0f, Tile(2, 4), m_Sway);
        AddSprite("Pine", { -4.0f, -7.0f }, 2.0f, Tile(2, 4), m_Sway);

        m_Player = m_Scene->CreateEntity<Player::EPlayer>("Player");

        m_Vignette = Material::Create(Shader::Create(EngineAssets::ShaderPath("shaders/post/Vignette")));
        m_Vignette->Set("Color", Vec4f(0.0f, 0.0f, 0.0f, 0.6f));
        m_Vignette->Set("Radius", 0.7f);
        m_Vignette->Set("Softness", 0.45f);
        m_Scene->AddPostEffect(m_Vignette);

        m_Fade = Material::Create(Shader::Create(EngineAssets::ShaderPath("shaders/post/Fade")));
        m_Fade->Set("Color", Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
        m_Fade->Set("Amount", 1.0f);
        m_Scene->AddPostEffect(m_Fade);

        m_Title = m_Scene->CreateEntity("Title");
        m_Title.GetComponent<RootEntityComponent>().ScreenOverlay = true;
        auto& title = m_Title.AddComponent<TextComponent>("Call of the Forest", 64.0f);
        title.Align = TextAlign::Center;

        m_Scene->OnPlay();
    }

    void OnDetach() override {
        m_Scene->OnStop();
    }

    void OnFixedUpdate(float dt) override {
        m_Scene->OnFixedUpdateRuntime(dt);
    }

    void OnUpdate(float ts) override {
        Ref<Window> window = Application::Get()->GetWindow();
        uint32_t width = window->GetWidth();
        uint32_t height = window->GetHeight();
        if (width > 0 && height > 0 && (width != m_ViewportWidth || height != m_ViewportHeight)) {
            m_ViewportWidth = width;
            m_ViewportHeight = height;
            m_Scene->OnViewportResize(width, height);
        }

        m_Time += ts;
        m_Sway->Set("Time", m_Time);

        if (m_Fade) {
            m_Fade->Set("Amount", 1.0f - m_Time / FadeInSeconds);
            if (m_Time >= FadeInSeconds) {
                m_Scene->RemovePostEffect(m_Fade);
                m_Fade = nullptr;
            }
        }

        UpdateTitle();

        Vec3f playerPosition = m_Player.GetComponent<TransformComponent>().Translation;
        m_Camera.GetComponent<TransformComponent>().Translation = { playerPosition.X, playerPosition.Y, 0.0f };

        m_Scene->OnUpdateRuntime(ts);
    }

private:

    void BuildMap() {
        constexpr uint32_t width = 32;
        constexpr uint32_t height = 20;

        Entity mapEntity = m_Scene->CreateEntity("Map");

        mapEntity.GetComponent<TransformComponent>().Translation = { -(float)width / 2.0f, (float)height / 2.0f, 0.0f };

        auto& map = mapEntity.AddComponent<TileMapComponent>(m_Tiles, width, height);
        map.AddLayer("Ground", TileIndex(0, 0));
        map.AddLayer("Decor");

        // Fixed seed so the meadow looks the same every run
        uint32_t seed = 1337;
        auto random = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 16) % 100; };
        for (uint32_t y = 0; y < height; y++) {
            for (uint32_t x = 0; x < width; x++) {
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
                   const Ref<Material>& material = nullptr) {
        Entity entity = m_Scene->CreateEntity(name);

        auto& transform = entity.GetComponent<TransformComponent>();
        transform.Translation = { position.X, position.Y, 0.0f };
        transform.Scale = { size, size, 1.0f };

        auto& sprite = entity.AddComponent<SpriteRendererComponent>();
        sprite.Texture = texture;
        sprite.Material = material;
    }

    void UpdateTitle() {
        if (!m_Title)
            return;

        auto& transform = m_Title.GetComponent<TransformComponent>();
        transform.Translation = { m_ViewportWidth * 0.5f, m_ViewportHeight - 120.0f, 0.0f };

        float fadeOutStart = FadeInSeconds + TitleHoldSeconds;
        float alpha = 1.0f - (m_Time - fadeOutStart) / TitleFadeSeconds;
        if (alpha <= 0.0f) {
            m_Scene->RemoveEntity(m_Title);
            m_Title = {};
            return;
        }

        m_Title.GetComponent<TextComponent>().Color.W = std::min(alpha, 1.0f);
    }

    Ref<Scene> m_Scene;
    Entity m_Camera;
    Entity m_Title;
    Player::EPlayer m_Player;
    Ref<TileSet> m_Tiles;
    Ref<Material> m_Sway;
    Ref<Material> m_Vignette;
    Ref<Material> m_Fade;
    static constexpr float FadeInSeconds = 1.5f;
    static constexpr float TitleHoldSeconds = 2.0f;
    static constexpr float TitleFadeSeconds = 1.5f;
    float m_Time = 0.0f;
    uint32_t m_ViewportWidth = 0;
    uint32_t m_ViewportHeight = 0;
};

static ApplicationSpecification GameSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class CallOfTheForest : public Application {
public:
    CallOfTheForest() : Application(this, WindowInfo("Call of the Forest", 1280, 720), GameSpec()) {
        PushLayer(CreateRef<GameLayer>());
    }
};

Nebula::Application* CreateApplication() {
    return new CallOfTheForest();
}
