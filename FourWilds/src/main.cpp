#include <art.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <player.h>
#include <title.h>

using namespace Thane;

static constexpr char s_TitleFade[] = "Title.Fade";

StrKey( Player );
StrKey( Camera );

StrKey( Sway   );
StrKey( Time   );

StrKey( Fade   );
StrKey( Amount );

class GameLayer : public Layer {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        m_Scene = AssetManager::Load<SceneAsset>(Application::Get()->GetProject().StartScene)->CreateScene();
        m_Sway = AssetManager::Load<Material>(StrKey::Sway);
        m_Fade = AssetManager::Load<Material>(StrKey::Fade);

        Player::EPlayer player = m_Scene->CreateEntity<Player::EPlayer>(StrKey::Player);
        m_Scene->CreateEntity<FollowCamera::ECamera>(StrKey::Camera, player);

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
        m_Sway->Set(StrKey::Time, m_Time);

        if (m_Fade) {
            m_Fade->Set(StrKey::Amount, 1.0f - m_Time / FourWilds::FadeInSeconds);
            if (m_Time >= FourWilds::FadeInSeconds) {
                m_Scene->RemovePostEffect(m_Fade);
                m_Fade = nullptr;
            }
        }

        m_Scene->OnUpdateRuntime(ts);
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
    FourWildsApp() : Application(this, ProjectSettings::Load(FourWilds::ProjectFile), GameSpec()) {
        ScriptTypes::Register<Title::Fade>(s_TitleFade);

        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
