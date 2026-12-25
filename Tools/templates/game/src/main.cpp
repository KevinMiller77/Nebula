#include <Thane.h>

using namespace Thane;

namespace Art {
    const AssetHandle<FontAsset> Font = { "Main", EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}

class GameLayer : public Layer {
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override {
        m_Scene = CreateRef<Scene>(RenderPassSpecification());

        CameraComponent& camera = m_Scene->CreateEntity("Camera").AddComponent<CameraComponent>();
        camera.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        camera.Camera.SetOrthographic(10.0f, -1.0f, 1.0f);

        TextComponent& title = m_Scene->CreateEntity("Title").AddComponent<TextComponent>(Application::Get()->GetProject().Name);
        title.Font = Art::Font.Load();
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
        m_Scene->OnUpdateRuntime(ts);
        m_Scene->OnDrawRuntime();
    }

private:
    Ref<Scene> m_Scene;
};

static ApplicationSpecification GameSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class Game : public Application {
public:
    Game() : Application(ProjectSettings::Load(PROJECT_FILE), GameSpec()) {
        PushLayer(CreateRef<GameLayer>());
    }
};

Application* CreateApplication() {
    return new Game();
}
