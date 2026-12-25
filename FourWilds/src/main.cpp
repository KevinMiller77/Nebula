#include <art.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <player.h>
#include <title.h>

using namespace Thane;

static constexpr char s_TitleFade[] = "Title.Fade";

Str( Player );
Str( Camera );
Str( Edge   );

Str( Sway   );
Str( Time   );

Str( Fade   );
Str( Amount );

static AABB2D GetMapBounds(Scene& scene) {
    Entity map(*scene.GetView<TileMapComponent>().begin(), &scene);
    Vec3f corner = map.GetWorldTransform().Translation;

    return map.GetComponent<TileMapComponent>().Map.Get()->GetBounds().GetMoved({ corner.X, corner.Y });
}

static void AddMapEdge(Scene& scene, const AABB2D& bounds) {
    constexpr float PlayerHalfWidth = 0.4f;
    constexpr float PlayerHeight = 1.4f;
    constexpr float Thickness = 1.0f;

    AABB2D inside = { bounds.Min + Vec2f(PlayerHalfWidth, 0.0f), bounds.Max - Vec2f(PlayerHalfWidth, PlayerHeight) };
    Vec2f start = inside.Min - Vec2f(Thickness), size = inside.Max - inside.Min + Vec2f(Thickness * 2.0f);

    auto& edge = scene.CreateEntity(Str::Edge).AddComponent<ColliderComponent2D>();
    edge.Add({ CollisionShape2D::Box(start, { Thickness, size.Y }), CollisionTags::Solid });
    edge.Add({ CollisionShape2D::Box({ inside.Max.X, start.Y }, { Thickness, size.Y }), CollisionTags::Solid });
    edge.Add({ CollisionShape2D::Box(start, { size.X, Thickness }), CollisionTags::Solid });
    edge.Add({ CollisionShape2D::Box({ start.X, inside.Max.Y }, { size.X, Thickness }), CollisionTags::Solid });
}

class GameLayer : public Layer {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        m_Scene = AssetManager::Load<SceneAsset>(Application::Get()->GetProject().StartScene)->CreateScene();
        m_Sway = AssetManager::Load<Material>(Str::Sway);
        m_Fade = AssetManager::Load<Material>(Str::Fade);

        Player::EPlayer player = m_Scene->CreateEntity<Player::EPlayer>(Str::Player);
        AABB2D bounds = GetMapBounds(*m_Scene);
        m_Scene->CreateEntity<FollowCamera::ECamera>(Str::Camera, player, bounds);
        AddMapEdge(*m_Scene, bounds);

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
        m_Sway->Set(Str::Time, m_Time);

        if (m_Fade) {
            m_Fade->Set(Str::Amount, 1.0f - m_Time / FourWilds::FadeInSeconds);
            if (m_Time >= FourWilds::FadeInSeconds) {
                m_Scene->RemovePostEffect(m_Fade);
                m_Fade = nullptr;
            }
        }

        m_Scene->OnUpdateRuntime(ts);
        m_Scene->OnDrawRuntime();
    }

    void OnEvent(Event& event) override {
        EventDispatcher(event).Dispatch<KeyPressedEvent>([](KeyPressedEvent& key) {
            if (key.GetKeyCode() == (int)KeyCode::F1 && key.GetRepeatCount() == 0)
                ShapeOutlines::SetEnabled(!ShapeOutlines::IsEnabled());

            return false;
        });
    }

private:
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
    FourWildsApp() : Application(ProjectSettings::Load(FourWilds::ProjectFile), GameSpec()) {
        ScriptTypes::Register<Title::Fade>(s_TitleFade);

        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
