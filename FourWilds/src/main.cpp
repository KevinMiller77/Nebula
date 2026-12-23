#include <art.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <map.h>
#include <player.h>
#include <title.h>

using namespace Thane;
using FourWilds::AssetPath;

namespace {
    namespace EntityNames {
        constexpr char Map[]    = "Map";
        constexpr char Pine[]   = "Pine";
        constexpr char Player[] = "Player";
        constexpr char Camera[] = "Camera";
        constexpr char Title[]  = "Title";
    }

    namespace SpriteNames {
        constexpr char Pine[] = "Pine";
    }

    namespace AssetPaths {
        constexpr char SwayShader[] = "shaders/Sway";
    }

    namespace SwayParameters {
        constexpr char Strength[] = "Strength";
        constexpr char Speed[]    = "Speed";
        constexpr char Time[]     = "Time";
    }

    namespace VignetteParameters {
        constexpr char Color[]    = "Color";
        constexpr char Radius[]   = "Radius";
        constexpr char Softness[] = "Softness";
    }

    namespace FadeParameters {
        constexpr char Color[]  = "Color";
        constexpr char Amount[] = "Amount";
    }
}

class GameLayer : public Layer {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        RenderPassSpecification passSpec;
        passSpec.ClearColor = { 0.1f, 0.14f, 0.1f, 1.0f };
        m_Scene = CreateRef<Scene>(passSpec);

        m_Tiles = CreateRef<TileSet>(Art::Tileset.Load()->GetTexture(), 32, 32);

        m_Sway = Material::Create(Shader::Create(AssetPath(AssetPaths::SwayShader)));
        m_Sway->Set(SwayParameters::Strength, 0.05f);
        m_Sway->Set(SwayParameters::Speed, 1.8f);

        m_Scene->CreateEntity<Map::EMap>(EntityNames::Map, m_Tiles);

        const Vec2f pines[] = {
            { -12.0f, 5.5f }, { -10.5f, 6.0f }, { -13.0f, -6.0f }, { 11.0f, 5.0f },
            { 12.5f, 4.0f }, { 10.0f, -7.0f }, { -4.0f, -8.0f }
        };
        Ref<Sprite> pine = AssetManager::Load<Sprite>(SpriteNames::Pine);
        for (const Vec2f& position : pines)
            AddSprite(EntityNames::Pine, position, pine, m_Sway);

        Player::EPlayer player = m_Scene->CreateEntity<Player::EPlayer>(EntityNames::Player);
        m_Scene->CreateEntity<FollowCamera::ECamera>(EntityNames::Camera, player);

        m_Vignette = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Vignette)));
        m_Vignette->Set(VignetteParameters::Color, Vec4f(0.0f, 0.0f, 0.0f, 0.6f));
        m_Vignette->Set(VignetteParameters::Radius, 0.7f);
        m_Vignette->Set(VignetteParameters::Softness, 0.45f);
        m_Scene->AddPostEffect(m_Vignette);

        m_Fade = Material::Create(Shader::Create(EngineAssets::Path(ShaderPaths::Fade)));
        m_Fade->Set(FadeParameters::Color, Vec4f(0.0f, 0.0f, 0.0f, 1.0f));
        m_Fade->Set(FadeParameters::Amount, 1.0f);
        m_Scene->AddPostEffect(m_Fade);

        m_Scene->CreateEntity<Title::ETitle>(EntityNames::Title);

        m_Scene->OnPlay();
    }

    void OnDetach() override {
        m_Scene->OnStop();
    }

    void OnFixedUpdate(float dt) override {
        m_Scene->OnFixedUpdateRuntime(dt);
    }

    void OnUpdate(float ts) override {
        m_Time += ts;
        m_Sway->Set(SwayParameters::Time, m_Time);

        if (m_Fade) {
            m_Fade->Set(FadeParameters::Amount, 1.0f - m_Time / FourWilds::FadeInSeconds);
            if (m_Time >= FourWilds::FadeInSeconds) {
                m_Scene->RemovePostEffect(m_Fade);
                m_Fade = nullptr;
            }
        }

        m_Scene->OnUpdateRuntime(ts);
    }

private:
    void AddSprite(const std::string& name, const Vec2f& position, const Ref<Sprite>& sprite, const Ref<Material>& material = nullptr) {
        Entity entity = m_Scene->CreateEntity(name);
        entity.GetComponent<TransformComponent>().Translation = { position.X, position.Y, 0.0f };

        auto& renderingComponent = entity.AddComponent<SpriteRendererComponent>();
        renderingComponent.Sprite = sprite;
        renderingComponent.Material = material;
    }

    Ref<Scene> m_Scene;
    Ref<TileSet> m_Tiles;

    Ref<Material> m_Sway;
    Ref<Material> m_Vignette;
    Ref<Material> m_Fade;

    float m_Time = 0.0f;
};

static ApplicationSpecification GameSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class FourWildsApp : public Application {
public:
    FourWildsApp() : Application(this, WindowInfo(FourWilds::GameName, 1280, 720), GameSpec()) {
        AssetManager::Open(FOURWILDS_ASSET_DIR);
        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
