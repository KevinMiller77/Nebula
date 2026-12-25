#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Meadow );
    Str( Tree   );

    constexpr char s_MeadowFile[] = "scenes/Meadow.thicket";

    struct Project {
        Project() {
            AssetTypes::Register<Sprite>();
            AssetTypes::Register<TextureAsset>();
            AssetTypes::Register<SceneAsset>();
            ComponentTypes::RegisterEngineTypes();

            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));
        }

        TempFolder Folder;
    };

    Entity FirstEntity(const Ref<Scene>& scene) {
        auto view = scene->GetView<TransformComponent>();
        REQUIRE(view.size() == 1);

        return { *view.begin(), scene.get() };
    }
}

TEST_SUITE("SceneAsset") {
    TEST_CASE("A scene is found and loaded by name after a restart") {
        Project project;
        Ref<Sprite> tree = CreateRef<Sprite>();
        REQUIRE(AssetManager::Save(tree, "Tree.thebble"));

        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->CreateEntity(Str::Tree).AddComponent<SpriteRendererComponent>().Sprite = tree;

        Ref<SceneAsset> meadow = CreateRef<SceneAsset>();
        meadow->SetCodeName(Str::Meadow);
        meadow->CopyFrom(*scene);
        REQUIRE(AssetManager::Save(meadow, s_MeadowFile));
        CHECK_FALSE(meadow->IsDirty());
        meadow = nullptr;

        REQUIRE(AssetManager::Open(project.Folder.Path(), "raw"));
        Ref<Scene> loaded = AssetManager::Load<SceneAsset>(Str::Meadow)->CreateScene();
        CHECK(FirstEntity(loaded).GetName() == Str::Tree);
        CHECK(FirstEntity(loaded).GetComponent<SpriteRendererComponent>().Sprite.GetID() == tree->GetID());
    }

    TEST_CASE("Every scene made from one asset is its own") {
        Project project;
        Ref<Scene> scene = CreateRef<Scene>(RenderPassSpecification());
        scene->CreateEntity(Str::Tree);

        SceneAsset asset;
        asset.CopyFrom(*scene);
        Ref<Scene> first = asset.CreateScene();
        FirstEntity(first).GetComponent<TransformComponent>().Translation.X = 5.0f;

        Ref<Scene> second = asset.CreateScene();
        CHECK(FirstEntity(second).GetComponent<TransformComponent>().Translation.X == 0.0f);
    }

    TEST_CASE("Scenes are thickets and everything else is a thebble") {
        Project project;
        CHECK_FALSE(AssetManager::Save(CreateRef<SceneAsset>(), "Meadow.thebble"));
        CHECK_FALSE(AssetManager::Save(CreateRef<Sprite>(), "Tree.thicket"));
        CHECK(AssetManager::Save(CreateRef<SceneAsset>(), "Meadow.thicket"));
        CHECK(AssetManager::Open(project.Folder.Path(), "raw"));
    }

    TEST_CASE("A missing scene gives an empty one") {
        Project project;
        Ref<Scene> scene = AssetManager::Load<SceneAsset>(Str::Meadow)->CreateScene();
        CHECK(scene->GetView<TransformComponent>().empty());
    }

    TEST_CASE("A broken scene file gives an empty scene, and the error has the line") {
        Project project;
        Ref<SceneAsset> meadow = CreateRef<SceneAsset>();
        meadow->SetCodeName(Str::Meadow);
        REQUIRE(AssetManager::Save(meadow, s_MeadowFile));
        std::filesystem::path file = project.Folder / "assets" / s_MeadowFile;
        std::string text;
        REQUIRE(LoadFile(file, text));
        for (const char* entities : { "\n    - Components: [Text]\n", "\n    {a: b}\n", "\n    - words\n" }) {
            REQUIRE(SaveFile(file, text.substr(0, text.find("Data:")) + "Data:\n  Entities:" + entities));
            REQUIRE(AssetManager::Open(project.Folder.Path(), "raw"));

            ErrorLog log;
            Ref<Scene> scene = AssetManager::Load<SceneAsset>(Str::Meadow)->CreateScene();
            CHECK(scene->GetView<TransformComponent>().empty());
            REQUIRE_FALSE(log.Errors.empty());
            CHECK(log.Errors[0].find("line 8") != std::string::npos);
        }
    }
}
