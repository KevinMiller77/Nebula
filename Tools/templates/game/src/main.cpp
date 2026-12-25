#include <Thane.h>

using namespace Thane;

Str( First  );

Str( Camera );
Str( Title  );

namespace Art {
    const AssetHandle<FontAsset> Font = { "Main", EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}

static void BuildFirst(Scene& scene) {
    CameraComponent& camera = scene.CreateEntity(Str::Camera).AddComponent<CameraComponent>();
    camera.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
    camera.Camera.SetOrthographic(10.0f, -1.0f, 1.0f);

    TextComponent& title = scene.CreateEntity(Str::Title).AddComponent<TextComponent>(Application::Get()->GetProject().Name);
    title.Font = Art::Font.Load();
    title.Align = TextAlign::Center;
}

static ProjectSettings GameProject() {
    ProjectSettings project = ProjectSettings::Load(PROJECT_FILE);
    project.Scenes = { { Str::First, BuildFirst } };
    project.StartScene = Scenes::GetID(Str::First);

    return project;
}

static ApplicationSpecification GameSpec() {
    ApplicationSpecification spec;
    spec.ImGui = false;
    return spec;
}

class Game : public Application {
public:
    Game() : Application(GameProject(), GameSpec()) {}
};

Application* CreateApplication() {
    return new Game();
}
