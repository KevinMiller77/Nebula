#include <demo_world.h>

using namespace Thane;

namespace Demo {
    Str( Player );
    Str( Meadow );
    Str( Ground );

    Str( Map    );
    Str( Camera );
    Str( Door   );

    static constexpr float ViewHeight = 11.25f;
    static constexpr float MapHeight = 12.0f;
    static constexpr float MapWidth = 20.0f;

    static constexpr int32_t GrassTile = 0;
    static constexpr int32_t PathTile = 6;
    static constexpr int32_t CaveTile = 23;

    static const Vec4f HeroColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    static const Vec4f FriendColor = { 0.55f, 0.8f, 1.0f, 1.0f };

    Entity FindByName(const std::string& name) {
        Scene* scene = Scenes::GetCurrent();
        for (entt::entity handle : scene->GetView<IdentityComponent>()) {
            if (Entity entity(handle, scene); entity.GetName() == name)
                return entity;
        }

        return {};
    }

    Entity FindPersistent(const std::string& name) {
        return Scenes::GetCurrent()->FindPersistent(name);
    }

    Entity FindCarried(const std::string& name) {
        Entity hero = FindPersistent(Str::Hero);
        if (!hero.HasComponent<ChildrenComponent>())
            return {};

        for (Entity child : hero.GetComponent<ChildrenComponent>().Children) {
            if (child.GetName() == name)
                return child;
        }

        return {};
    }

    // Also those that got a number, because their name was taken
    size_t CountCalled(const std::string& name) {
        Scene* scene = Scenes::GetCurrent();
        size_t count = 0;
        for (entt::entity handle : scene->GetView<IdentityComponent>())
            count += Entity(handle, scene).GetComponent<IdentityComponent>().WantedName == name ? 1 : 0;

        return count;
    }

    std::string GetIDText(Entity entity) {
        return entity ? entity.GetComponent<IdentityComponent>().ID.ToString() : "";
    }

    Vec2f GetPlace(Entity entity) {
        Vec3f place = entity.GetWorldTransform().Translation;
        return { place.X, place.Y };
    }

    void Place(Entity entity, const Vec2f& place) {
        entity.GetComponent<TransformComponent>().Translation = { place.X, place.Y, 0.0f };
    }

    void PutInto(Entity entity, Entity parent, const Vec2f& place) {
        entity.SetParent(parent);
        Place(entity, place);
        entity.GetComponent<SpriteRendererComponent>().SortOffset = -2.0f;
    }

    void ShowSprite(Entity entity, const std::string& sprite) {
        entity.GetComponent<SpriteRendererComponent>().Sprite = AssetManager::Load<Sprite>(sprite);
    }

    static Entity AddThing(Scene& scene, const std::string& name, const std::string& sprite, const Vec2f& place) {
        Entity thing = scene.CreateEntity(name);
        thing.AddComponent<SpriteRendererComponent>();
        ShowSprite(thing, sprite);
        Place(thing, place);

        return thing;
    }

    static Entity AddPerson(Scene& scene, const std::string& name, const Vec2f& place, const Vec4f& color) {
        Entity person = scene.CreateEntity(name);
        person.AddComponent<SpriteRendererComponent>(color);
        person.AddComponent<SpriteAnimatorComponent>(AssetManager::Load<AnimStateMachine>(Str::Player));
        Place(person, place);

        return person;
    }

    static void AddPlace(Scene& scene, int32_t groundTile, const Vec2f& door) {
        Ref<TileMap> map = CreateRef<TileMap>(AssetManager::Load<TileSet>(Str::Meadow), (uint32_t)MapWidth, (uint32_t)MapHeight);
        map->AddLayer(Str::Ground, groundTile);
        map->Fill(0, 0, 5, (uint32_t)MapWidth, 2, PathTile);

        Entity mapEntity = scene.CreateEntity(Str::Map);
        mapEntity.AddComponent<TileMapComponent>(map);
        Place(mapEntity, { 0.0f, MapHeight });

        Entity camera = scene.CreateEntity(Str::Camera);
        SceneCamera& view = camera.AddComponent<CameraComponent>().Camera;
        view.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        view.SetOrthographic(ViewHeight, -1.0f, 1.0f);
        Place(camera, { MapWidth * 0.5f, MapHeight - ViewHeight * 0.5f });

        Entity entryPoint = scene.CreateEntity(Str::Door);
        entryPoint.AddComponent<EntryPointComponent>(true);
        Place(entryPoint, door);
    }

    void BuildField(Scene& scene) {
        AddPlace(scene, GrassTile, FieldDoor);

        AddPerson(scene, Str::Hero, { 9.0f, 6.0f }, HeroColor).AddComponent<PersistentComponent>(Str::Hero, Reach::EveryScene);
        AddPerson(scene, Str::Friend, { 14.0f, 8.0f }, FriendColor);

        AddThing(scene, Str::Chest, Str::Chest, { 3.0f, 8.0f }).AddComponent<PersistentComponent>();
        AddThing(scene, Str::Key, Str::Key, { 6.0f, 8.0f }).AddComponent<PersistentComponent>();

        AddThing(scene, SpriteNames::RedPotion, SpriteNames::RedPotion, { 3.0f, 4.2f }).AddComponent<PersistentComponent>();
        AddThing(scene, SpriteNames::BluePotion, SpriteNames::BluePotion, { 6.0f, 4.2f });

        Entity barrel = AddThing(scene, Str::Barrel, Str::Barrel, { 11.5f, 4.2f });
        barrel.AddComponent<Hits>();
        barrel.AddComponent<PersistentComponent>();
    }

    void BuildCave(Scene& scene) {
        AddPlace(scene, CaveTile, CaveDoor);

        AddThing(scene, Str::Key, Str::Key, { 6.0f, 8.0f }).AddComponent<PersistentComponent>();
        AddThing(scene, Str::Gate, Str::Gate, { 10.0f, 8.0f }).AddComponent<PersistentComponent>();
    }
}
