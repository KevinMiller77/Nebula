#include <art.h>
#include <fourwilds_common.h>
#include <follow_camera.h>
#include <player.h>
#include <title.h>

using namespace Thane;

namespace {
    namespace SceneNames {
        constexpr char Meadow[] = "Meadow";
    }

    namespace ScriptNames {
        constexpr char TitleFade[] = "Title.Fade";
    }

    namespace EntityNames {
        constexpr char Player[] = "Player";
        constexpr char Camera[] = "Camera";
    }

    namespace MaterialNames {
        constexpr char Sway[] = "Sway";
        constexpr char Fade[] = "Fade";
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
        m_Scene = AssetManager::Load<SceneAsset>(SceneNames::Meadow)->CreateScene();
        m_Sway = AssetManager::Load<Material>(MaterialNames::Sway);
        m_Fade = AssetManager::Load<Material>(MaterialNames::Fade);

        Player::EPlayer player = m_Scene->CreateEntity<Player::EPlayer>(EntityNames::Player);
        m_Scene->CreateEntity<FollowCamera::ECamera>(EntityNames::Camera, player);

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
    FourWildsApp() : Application(this, WindowInfo(FourWilds::GameName, 1280, 720), GameSpec()) {
        ScriptTypes::Register<Title::Fade>(ScriptNames::TitleFade);

        AssetManager::Open(FourWilds::ProjectFolder, FourWilds::RawFolder);
        PushLayer(CreateRef<GameLayer>());
    }
};

Thane::Application* CreateApplication() {
    return new FourWildsApp();
}
