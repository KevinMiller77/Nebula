#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Thane.h>
#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Str( ClearColor     );
    Str( Entities       );
    Str( Id             );

    Str( Components     );
    Str( SpriteRenderer );
    Str( Color          );
    Str( Scripts        );

    Str( Target         );
    Str( Loot           );
    Str( Gold           );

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
        return scene->FindEntity(entity.GetComponent<IdentityComponent>().ID);
    }

    struct Follow {
        Entity Target;
    };

    void SaveFollow(Entity entity, YAML::Node& data) {
        data[Str::Target] = entity.GetComponent<Follow>().Target.GetComponent<IdentityComponent>().ID.ToString();
    }

    void LoadFollow(Entity entity, const YAML::Node& data) {
        entity.GetComponent<Follow>().Target = entity.GetScene()->FindEntity(Thane::GUID::FromString(data[Str::Target].as<std::string>()));
    }

    struct Unregistered {
        int Value = 0;
    };
}

TEST_SUITE("SceneSerializer") {
    TEST_CASE("Sprite and map colliders that are switched off stay off") {
        Ref<Scene> scene = NewScene();
        Entity tree = scene->CreateEntity("Tree");
        tree.AddComponent<SpriteColliderComponent>().Enabled = false;
        tree.AddComponent<TileMapColliderComponent>().Enabled = false;

        Ref<Scene> copy = SaveAndLoad(scene);
        CHECK_FALSE(Same(copy, tree).GetComponent<SpriteColliderComponent>().Enabled);
        CHECK_FALSE(Same(copy, tree).GetComponent<TileMapColliderComponent>().Enabled);
    }

    TEST_CASE("Broken entities and effects are left out, and the rest of the scene loads") {
        NewScene();
        Ref<Scene> scene = SceneSerializer::Deserialize(YAML::Load("{PostEffects: [[1]], Entities: [5, {Name: Tree, Components: {Transform: 3}, Children: [7]}]}"));

        CHECK(scene->GetView<TransformComponent>().size() == 1);
    }

    TEST_CASE("The clear color of a scene can be set and is saved") {
        Ref<Scene> scene = NewScene();
        scene->SetClearColor({ 0.2f, 0.4f, 0.6f, 1.0f });

        CHECK(Saved(SaveAndLoad(scene))[Str::ClearColor].as<Vec4f>() == Vec4f(0.2f, 0.4f, 0.6f, 1.0f));
    }

    TEST_CASE("A mover keeps its velocity") {
        Ref<Scene> scene = NewScene();
        Entity cart = scene->CreateEntity("Cart");
        cart.AddComponent<MoverComponent2D>().Velocity = { 2.0f, -1.5f };

        Ref<Scene> copy = SaveAndLoad(scene);
        CHECK(Same(copy, cart).GetComponent<MoverComponent2D>().Velocity == Vec2f(2.0f, -1.5f));
    }

    TEST_CASE("An entity keeps its colliders and what is switched off") {
        Ref<Scene> scene = NewScene();
        Entity hero = scene->CreateEntity("Hero");
        auto& collider = hero.AddComponent<ColliderComponent2D>();
        collider.Add({ CollisionShape2D::Capsule({ -1.0f, 0.0f }, { 1.0f, 0.0f }, 0.5f), "Body", "Feet" });
        collider.Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 2.0f, 1.0f }), "Attack", "Blade" });
        collider.SetEnabled("Blade", false);

        Ref<Scene> copy = SaveAndLoad(scene);
        auto& loaded = Same(copy, hero).GetComponent<ColliderComponent2D>();
        REQUIRE(loaded.GetColliders().size() == 2);
        CHECK(loaded.Find("Feet")->Shape.Type == CollisionShape2D::ShapeType::Capsule);
        CHECK(loaded.Find("Feet")->Shape.Radius == 0.5f);
        CHECK(loaded.Find("Feet")->Enabled);
        CHECK(loaded.Find("Blade")->Tag == "Attack");
        CHECK_FALSE(loaded.Find("Blade")->Enabled);
    }

    TEST_CASE("A child can have the same name as an entity without a parent") {
        Ref<Scene> scene = NewScene();
        Entity knight = scene->CreateEntity("Knight");
        Entity held = scene->CreateEntity("Sword");
        held.SetParent(knight);
        Entity dropped = scene->CreateEntity("Sword");
        dropped.GetComponent<TransformComponent>().Translation.X = 1.0f;

        Ref<Scene> copy = SaveAndLoad(scene);
        CHECK(Same(copy, held).GetName() == "Sword");
        CHECK(Same(copy, dropped).GetName() == "Sword");
    }

    TEST_CASE("Entities keep their ID, order, transform and children") {
        Ref<Scene> scene = NewScene();
        Entity tree = scene->CreateEntity("Tree");
        Entity bird = scene->CreateEntity("Bird");
        Entity rock = scene->CreateEntity("Rock");
        bird.SetParent(tree);
        rock.AddComponent<ScreenOverlayComponent>();

        auto& transform = bird.GetComponent<TransformComponent>();
        transform.Translation = { 1.0f, 2.0f, 3.0f };
        transform.InheritScale = true;
        transform.LineCoords[1] = { 4.0f, 5.0f, 6.0f };

        YAML::Node entities = Saved(scene)[Str::Entities];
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
        CHECK(Same(loaded, rock).HasComponent<ScreenOverlayComponent>());
    }

    TEST_CASE("A screen overlay stays one after it had a parent") {
        Ref<Scene> scene = NewScene();
        Entity menu = scene->CreateEntity("Menu");
        Entity title = scene->CreateEntity("Title");
        title.AddComponent<ScreenOverlayComponent>();
        title.SetParent(menu);

        Ref<Scene> loaded = SaveAndLoad(scene);
        Entity sameTitle = Same(loaded, title);
        sameTitle.ClearParent();
        CHECK(sameTitle.HasComponent<ScreenOverlayComponent>());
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

        scene->RemovePostEffect(fade);
        CHECK_FALSE(Saved(scene)["PostEffects"]);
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
        wide.GetComponent<CameraComponent>().RoundsToPixels = false;
        scene->SetPrimaryCamera(wide);

        Ref<Scene> loaded = SaveAndLoad(scene);
        SceneCamera& camera = Same(loaded, wide).GetComponent<CameraComponent>().Camera;
        CHECK(camera.WantsMainCamera());
        CHECK(camera.GetProjectionType() == SceneCamera::ProjectionType::Perspective);
        CHECK(camera.GetPerspectiveVerticalFOV() == 60.0f);
        CHECK_FALSE(Same(loaded, wide).GetComponent<CameraComponent>().RoundsToPixels);
        CHECK_FALSE(Same(loaded, close).GetComponent<CameraComponent>().Camera.WantsMainCamera());
    }

    TEST_CASE("A camera keeps what it follows, and how") {
        Ref<Scene> scene = NewScene();
        Entity hero = scene->CreateEntity("Hero");
        Entity eye = scene->CreateEntity("Eye");
        Entity fixed = scene->CreateEntity("Fixed");
        fixed.AddComponent<CameraFollowComponent2D>();

        auto& follow = eye.AddComponent<CameraFollowComponent2D>(hero);
        follow.DeadZone = { 1.0f, 0.5f };
        follow.Smoothing = 0.2f;
        follow.JumpDistance = 2.0f;
        follow.Bounds = AABB2D { { -4.0f, -3.0f }, { 4.0f, 3.0f } };

        Ref<Scene> loaded = SaveAndLoad(scene);
        const auto& same = Same(loaded, eye).GetComponent<CameraFollowComponent2D>();
        CHECK(same.Target == Same(loaded, hero));
        CHECK(same.DeadZone == Vec2f(1.0f, 0.5f));
        CHECK(same.Smoothing == 0.2f);
        CHECK(same.JumpDistance == 2.0f);
        REQUIRE(same.Bounds);
        CHECK(same.Bounds->Min == Vec2f(-4.0f, -3.0f));
        CHECK(same.Bounds->Max == Vec2f(4.0f, 3.0f));

        CHECK_FALSE(Same(loaded, fixed).GetComponent<CameraFollowComponent2D>().Target.IsValid());
        CHECK_FALSE(Same(loaded, fixed).GetComponent<CameraFollowComponent2D>().Bounds);
    }

    TEST_CASE("Sounds and meshes are saved as links") {
        Ref<Scene> scene = NewScene();
        Entity entity = scene->CreateEntity("Birds");
        Ref<Sound> birds = CreateRef<Sound>();
        Ref<Mesh> tree = CreateRef<Mesh>();
        entity.AddComponent<SoundPlayerComponent>().Player = SoundPlayer::Create(birds, false, true, 0.5f);
        entity.GetComponent<SoundPlayerComponent>().PlaysWhilePaused = true;
        entity.AddComponent<MeshComponent>().Mesh = tree;

        Ref<Scene> loadedScene = SaveAndLoad(scene);
        Entity loaded = Same(loadedScene, entity);
        const Ref<SoundPlayer>& player = loaded.GetComponent<SoundPlayerComponent>().Player;
        CHECK(player->GetSound().GetID() == birds->GetID());
        CHECK(player->GetLoop());
        CHECK(player->GetGain() == 0.5f);
        CHECK(loaded.GetComponent<SoundPlayerComponent>().PlaysWhilePaused);
        CHECK(loaded.GetComponent<MeshComponent>().Mesh.GetID() == tree->GetID());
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
        CHECK(data[Str::Entities][0][Str::Components].size() == 1);

        data[Str::Entities][0][Str::Components][Str::Loot][Str::Gold] = 5;
        YAML::Node again = Saved(SceneSerializer::Deserialize(data));
        CHECK(again[Str::Entities][0][Str::Components][Str::Loot][Str::Gold].as<int>() == 5);
    }

    TEST_CASE("Broken entities load as far as they can") {
        Ref<Scene> scene = NewScene();
        Entity first = scene->CreateEntity("First");
        first.AddComponent<SpriteRendererComponent>();
        scene->CreateEntity("Second");

        YAML::Node data = Saved(scene);
        data[Str::Entities][0][Str::Components][Str::SpriteRenderer][Str::Color] = "red";
        data[Str::Entities][1][Str::Id] = data[Str::Entities][0][Str::Id].as<std::string>();

        Ref<Scene> loaded = SceneSerializer::Deserialize(data);
        CHECK(loaded->GetView<TransformComponent>().size() == 2);
        CHECK(Same(loaded, first).GetName() == "First");
    }

    TEST_CASE("Animators, tile maps and text are saved") {
        Ref<Scene> scene = NewScene();
        Ref<AnimStateMachine> machine = CreateRef<AnimStateMachine>();
        Ref<TileMap> map = CreateRef<TileMap>();
        Ref<FontAsset> font = CreateRef<FontAsset>();

        Entity player = scene->CreateEntity("Player");
        player.AddComponent<SpriteAnimatorComponent>(machine).Animator->SetFacingAngle(90.0f);
        player.GetComponent<SpriteAnimatorComponent>().Animator->PlayRate = 2.0f;
        player.AddComponent<SpriteRendererComponent>().Sprite = CreateRef<Sprite>();

        Entity ground = scene->CreateEntity("Ground");
        ground.AddComponent<TileMapComponent>(map);

        Entity sign = scene->CreateEntity("Sign");
        auto& text = sign.AddComponent<TextComponent>("Two\nlines", 24.0f);
        text.Font = font;
        text.Align = TextAlign::Center;
        text.PromptSize = 1.5f;

        Ref<Scene> loaded = SaveAndLoad(scene);
        const Ref<AnimInstance>& animator = Same(loaded, player).GetComponent<SpriteAnimatorComponent>().Animator;
        CHECK(animator->GetStateMachine().GetID() == machine->GetID());
        CHECK(animator->GetFacingAngle() == 90.0f);
        CHECK(animator->PlayRate == 2.0f);
        CHECK_FALSE(Same(loaded, player).GetComponent<SpriteRendererComponent>().Sprite.GetID().IsValid());

        CHECK(Same(loaded, ground).GetComponent<TileMapComponent>().Map.GetID() == map->GetID());

        const auto& loadedText = Same(loaded, sign).GetComponent<TextComponent>();
        CHECK(loadedText.Text == "Two\nlines");
        CHECK(loadedText.Font.GetID() == font->GetID());
        CHECK(loadedText.Align == TextAlign::Center);
        CHECK(loadedText.Size == 24.0f);
        CHECK(loadedText.PromptSize == 1.5f);
    }

    TEST_CASE("An entity keeps its type if that has a name") {
        struct Fox : Entity { explicit Fox(Entity entity) : Entity(entity) {} };
        struct Owl : Entity { explicit Owl(Entity entity) : Entity(entity) {} };
        EntityTypes::Register<Fox>("Fox");

        Ref<Scene> scene = NewScene();
        Entity fox = scene->CreateEntity<Fox>("Fox"), owl = scene->CreateEntity<Owl>("Owl");
        ErrorLog log;
        EntityTypes::Register<Owl>("Fox");
        CHECK(log.Errors.size() == 1);

        Ref<Scene> loaded = SaveAndLoad(scene);
        CHECK(Same(loaded, fox).Is<Fox>());
        CHECK_FALSE(Same(loaded, owl).Is<Owl>());

        YAML::Node data = YAML::Load("Entities: [{Name: Bear, Type: Bear}]");
        CHECK(Saved(SceneSerializer::Deserialize(data))["Entities"][0]["Type"].as<std::string>() == "Bear");
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("Scripts are saved by name, even unknown ones") {
        class Walk : public NativeScript {};
        class Unnamed : public NativeScript {};
        ScriptTypes::Register<Walk>("Walk");

        Ref<Scene> scene = NewScene();
        Entity player = scene->CreateEntity("Player");
        player.AddComponent<NativeScriptComponent>().Bind<Walk>().Bind<Unnamed>().Bind("Missing");

        YAML::Node scripts = Saved(scene)[Str::Entities][0][Str::Components][Str::Scripts];
        REQUIRE(scripts.size() == 2);
        CHECK(scripts[0].as<std::string>() == "Walk");
        CHECK(scripts[1].as<std::string>() == "Missing");

        Ref<Scene> loaded = SaveAndLoad(scene);
        loaded->OnPlay();
        CHECK(Same(loaded, player).GetScript<Walk>());
    }
}
