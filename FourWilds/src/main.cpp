#include <cstdlib>

#include <art.h>
#include <demo.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <player.h>
#include <title.h>

using namespace Thane;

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

class GameLayer : public Layer, public EventListener<SceneEntered> {
public:
    GameLayer() : Layer("GameLayer") {}

    using Layer::OnEvent;

    void OnAttach() override {
        m_Sway = AssetManager::Load<Material>(Str::Sway);
        m_Fade = AssetManager::Load<Material>(Str::Fade);
    }

    void OnEvent(const SceneEntered& entered) override {
        Player::EPlayer player = entered.Scene.CreateEntity<Player::EPlayer>(Str::Player);
        AABB2D bounds = GetMapBounds(entered.Scene);
        entered.Scene.CreateEntity<FollowCamera::ECamera>(Str::Camera, player, bounds);
        AddMapEdge(entered.Scene, bounds);
    }

    void OnUpdate(float ts) override {
        m_Time += ts;
        m_Sway->Set(Str::Time, m_Time);

        if (m_Fade) {
            m_Fade->Set(Str::Amount, 1.0f - m_Time / FourWilds::FadeInSeconds);
            if (m_Time >= FourWilds::FadeInSeconds) {
                if (Scene* scene = Scenes::GetCurrent())
                    scene->RemovePostEffect(m_Fade);

                m_Fade = nullptr;
            }
        }
    }

    void OnEvent(Event& event) override {
        EventDispatcher(event).Dispatch<KeyPressedEvent>([](KeyPressedEvent& key) {
            if (key.GetKeyCode() == (int)KeyCode::F1 && key.GetRepeatCount() == 0)
                ShapeOutlines::SetEnabled(!ShapeOutlines::IsEnabled());

            return false;
        });
    }

private:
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
        RegisterTypes<Title::Fade>();

        PushLayer(CreateRef<GameLayer>());
    }
};

class DemoApp : public Application {
public:
    DemoApp() : Application(Demo::GetProject(), GameSpec()) {
        PushLayer(CreateRef<Demo::Director>());
    }
};

Thane::Application* CreateApplication() {
    if (std::getenv(Demo::SwitchedOnBy))
        return new DemoApp();

    return new FourWildsApp();
}
