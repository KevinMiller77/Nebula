#include <art.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <map.h>
#include <player.h>
#include <title.h>

using namespace Thane;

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

    namespace TileMapNames {
        constexpr char Meadow[] = "Meadow";
    }

    namespace MaterialNames {
        constexpr char Sway[]     = "Sway";
        constexpr char Vignette[] = "Vignette";
        constexpr char Fade[]     = "Fade";
    }

    namespace SwayParameters {
        constexpr char Time[] = "Time";
    }

    namespace FadeParameters {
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

        m_Sway = AssetManager::Load<Material>(MaterialNames::Sway);

        m_Scene->CreateEntity<Map::EMap>(EntityNames::Map, AssetManager::Load<TileMap>(TileMapNames::Meadow));

        const Vec2f pines[] = {
            { -12.0f, 5.5f }, { -10.5f, 6.0f }, { -13.0f, -6.0f }, { 11.0f, 5.0f },
            { 12.5f, 4.0f }, { 10.0f, -7.0f }, { -4.0f, -8.0f }
        };
        Ref<Sprite> pine = AssetManager::Load<Sprite>(SpriteNames::Pine);
        for (const Vec2f& position : pines)
            AddSprite(EntityNames::Pine, position, pine, m_Sway);

        Player::EPlayer player = m_Scene->CreateEntity<Player::EPlayer>(EntityNames::Player);
        m_Scene->CreateEntity<FollowCamera::ECamera>(EntityNames::Camera, player);

        m_Scene->AddPostEffect(AssetManager::Load<Material>(MaterialNames::Vignette));

        m_Fade = AssetManager::Load<Material>(MaterialNames::Fade);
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

    Ref<Material> m_Sway;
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
        AssetManager::Open(FourWilds::ProjectFolder, FourWilds::RawFolder);
        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
