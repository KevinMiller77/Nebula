#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Thane.h>

using namespace Thane;

namespace {
    namespace Keys {
        constexpr char Entities[]       = "Entities";
        constexpr char Id[]             = "Id";

        constexpr char Components[]     = "Components";
        constexpr char SpriteRenderer[] = "SpriteRenderer";
        constexpr char Color[]          = "Color";

        constexpr char Target[]         = "Target";
        constexpr char Loot[]           = "Loot";
        constexpr char Gold[]           = "Gold";
    }

    Ref<Scene> NewScene() {
        ComponentTypes::RegisterEngineTypes();

        return CreateRef<Scene>(RenderPassSpecification());
    }

    YAML::Node Saved(const Ref<Scene>& scene) {
        YAML::Node data;
        SceneSerializer::Serialize(*scene, data);

        return YAML::Load(YAML::Dump(data));
    }

    Ref<Scene> SaveAndLoad(const Ref<Scene>& scene) {
        YAML::Node data = Saved(scene);
        Ref<Scene> loaded = SceneSerializer::Deserialize(data);
        CHECK(YAML::Dump(Saved(loaded)) == YAML::Dump(data));

        return loaded;
    }

    Entity Same(const Ref<Scene>& scene, Entity entity) {
        return scene->FindEntity(entity.GetComponent<TagComponent>().ID);
    }

    struct Follow {
        Entity Target;
    };

    void SaveFollow(Entity entity, YAML::Node& data) {
        data[Keys::Target] = entity.GetComponent<Follow>().Target.GetComponent<TagComponent>().ID.ToString();
    }

    void LoadFollow(Entity entity, const YAML::Node& data) {
        entity.GetComponent<Follow>().Target = entity.GetScene()->FindEntity(Thane::GUID::FromString(data[Keys::Target].as<std::string>()));
    }

    struct Unregistered {
        int Value = 0;
    };
}

TEST_SUITE("SceneSerializer") {
    TEST_CASE("Entities keep their ID, order, transform and children") {
        Ref<Scene> scene = NewScene();
        Entity tree = scene->CreateEntity("Tree");
        Entity bird = scene->CreateEntity("Bird");
        Entity rock = scene->CreateEntity("Rock");
        bird.SetParent(tree);
        rock.GetComponent<RootEntityComponent>().ScreenOverlay = true;

        auto& transform = bird.GetComponent<TransformComponent>();
        transform.Translation = { 1.0f, 2.0f, 3.0f };
        transform.InheritScale = true;
        transform.LineCoords[1] = { 4.0f, 5.0f, 6.0f };

        YAML::Node entities = Saved(scene)[Keys::Entities];
        REQUIRE(entities.size() == 2);
        CHECK(entities[0]["Name"].as<std::string>() == "Tree");
        CHECK(entities[1]["Name"].as<std::string>() == "Rock");

        Ref<Scene> loaded = SaveAndLoad(scene);
        Entity sameBird = Same(loaded, bird);
        REQUIRE(sameBird);
        CHECK(sameBird.GetParent() == Same(loaded, tree));
        CHECK(sameBird.GetComponent<TransformComponent>().Translation.Y == 2.0f);
        CHECK(sameBird.GetComponent<TransformComponent>().InheritScale);
        CHECK(sameBird.GetComponent<TransformComponent>().LineCoords[1].Z == 6.0f);
        CHECK(Same(loaded, rock).GetComponent<RootEntityComponent>().ScreenOverlay);
    }

    TEST_CASE("The clear color and post effects are saved") {
        NewScene();
        RenderPassSpecification spec;
        spec.ClearColor = { 0.25f, 0.5f, 0.75f, 1.0f };
        Ref<Scene> scene = CreateRef<Scene>(spec);
        Ref<Material> fade = CreateRef<Material>();
        scene->AddPostEffect(fade);

        YAML::Node data = Saved(scene);
        CHECK(data["ClearColor"][1].as<float>() == 0.5f);
        CHECK(data["PostEffects"][0].as<std::string>() == fade->GetID().ToString());
        SaveAndLoad(scene);
    }

    TEST_CASE("A sprite keeps its links and look") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Tree");
        auto& sprite = entity.AddComponent<SpriteRendererComponent>();
        Ref<Sprite> tree = CreateRef<Sprite>();
        Ref<Material> sway = CreateRef<Material>();
        sprite.Sprite = tree;
        sprite.Material = sway;
        sprite.FlipX = true;
        sprite.SortLayer = -2;
        sprite.YSort = false;
        sprite.SortOffset = 0.5f;

        Ref<Scene> loadedScene = SaveAndLoad(scene);
        const auto& loaded = Same(loadedScene, entity).GetComponent<SpriteRendererComponent>();
        CHECK(loaded.Sprite.GetID() == tree->GetID());
        CHECK(loaded.Material.GetID() == sway->GetID());
        CHECK(loaded.FlipX);
        CHECK(loaded.SortLayer == -2);
        CHECK_FALSE(loaded.YSort);
        CHECK(loaded.SortOffset == 0.5f);
    }

    TEST_CASE("The main camera stays the main one") {
        Ref<Scene> scene = NewScene();
        Entity wide = scene->CreateEntity("Wide");
        Entity close = scene->CreateEntity("Close");
        wide.AddComponent<CameraComponent>().Camera.SetPerspective(60.0f, 0.5f, 50.0f);
        close.AddComponent<CameraComponent>().Camera.WantsMainCamera(false);
        wide.GetComponent<CameraComponent>().Camera.WantsMainCamera(false);
        scene->SetPrimaryCamera(wide);

        Ref<Scene> loaded = SaveAndLoad(scene);
        SceneCamera& camera = Same(loaded, wide).GetComponent<CameraComponent>().Camera;
        CHECK(camera.WantsMainCamera());
        CHECK(camera.GetProjectionType() == SceneCamera::ProjectionType::Perspective);
        CHECK(camera.GetPerspectiveVerticalFOV() == 60.0f);
        CHECK_FALSE(Same(loaded, close).GetComponent<CameraComponent>().Camera.WantsMainCamera());
    }

    TEST_CASE("Sounds and meshes are saved as links") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Birds");
        Ref<Sound> birds = CreateRef<Sound>();
        Ref<Mesh> tree = CreateRef<Mesh>();
        entity.AddComponent<AudioSourceComponent>().Source = AudioSource::Create(birds, false, true, 0.5f);
        entity.AddComponent<MeshComponent>().m_Mesh = tree;

        Ref<Scene> loadedScene = SaveAndLoad(scene);
        Entity loaded = Same(loadedScene, entity);
        const Ref<AudioSource>& source = loaded.GetComponent<AudioSourceComponent>().Source;
        CHECK(source->GetSound().GetID() == birds->GetID());
        CHECK(source->GetLoop());
        CHECK(source->GetGain() == 0.5f);
        CHECK(loaded.GetComponent<MeshComponent>().m_Mesh.GetID() == tree->GetID());
    }

    TEST_CASE("A game's component can refer to another entity") {
        ComponentTypes::Register<Follow>("Follow", SaveFollow, LoadFollow);
        Ref<Scene> scene = NewScene();
        Entity camera = scene->CreateEntity("Camera");
        Entity player = scene->CreateEntity("Player");
        camera.AddComponent<Follow>().Target = player;

        Ref<Scene> loaded = SaveAndLoad(scene);
        CHECK(Same(loaded, camera).GetComponent<Follow>().Target == Same(loaded, player));
    }

    TEST_CASE("Components nobody registered are kept from a file, and left out from code") {
        Ref<Scene> scene = NewScene();
        scene->CreateEntity("Chest").AddComponent<Unregistered>();
        YAML::Node data = Saved(scene);
        CHECK(data[Keys::Entities][0][Keys::Components].size() == 1);

        data[Keys::Entities][0][Keys::Components][Keys::Loot][Keys::Gold] = 5;
        YAML::Node again = Saved(SceneSerializer::Deserialize(data));
        CHECK(again[Keys::Entities][0][Keys::Components][Keys::Loot][Keys::Gold].as<int>() == 5);
    }

    TEST_CASE("Broken entities load as far as they can") {
        Ref<Scene> scene = NewScene();
        Entity first = scene->CreateEntity("First");
        first.AddComponent<SpriteRendererComponent>();
        scene->CreateEntity("Second");

        YAML::Node data = Saved(scene);
        data[Keys::Entities][0][Keys::Components][Keys::SpriteRenderer][Keys::Color] = "red";
        data[Keys::Entities][1][Keys::Id] = data[Keys::Entities][0][Keys::Id].as<std::string>();

        Ref<Scene> loaded = SceneSerializer::Deserialize(data);
        CHECK(loaded->GetView<TransformComponent>().size() == 2);
        CHECK(Same(loaded, first).GetComponent<TagComponent>().Tag == "First");
    }
}
