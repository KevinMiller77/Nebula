#include "SceneSerializer.h"

#include <algorithm>
#include <map>
#include <unordered_set>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Core/ThaneCommon.h>
#include <Graphics/Material.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Scene/ComponentTypes.h>
#include <Scene/EntityTypes.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( ClearColor  );
    Str( PostEffects );
    Str( Entities    );

    Str( Name        );
    Str( Id          );
    Str( Type        );

    Str( Components  );
    Str( Children    );

    LogStr( EntitiesNotAList,  "Entities and Children should be a list" );
    LogStr( EntityNotAMap,     "An entity should have fields, such as Name and Components" );
    LogStr( ComponentsNotAMap, "Components should be names with their data" );

    // Saved again as they were, so a scene can be edited without the game's code
    struct UnknownComponents {
        std::string EntityType;
        std::map<std::string, YAML::Node> DataByName;
    };

    using SavedEntity = std::pair<Entity, YAML::Node>;

    void SceneSerializer::WarnAboutUnregistered(Entity entity, const PersistentComponent* forgets) {
        static const entt::id_type savedElsewhere[] = {
            entt::type_info<IdentityComponent>::id(),
            entt::type_info<RootEntityComponent>::id(),
            entt::type_info<ChildrenComponent>::id(),
            entt::type_info<ParentComponent>::id(),
            entt::type_info<EntityClassComponent>::id(),
            entt::type_info<UnknownComponents>::id()
        };

        size_t missing = 0;
        entity.GetScene()->m_Registry.visit(entity, [&](entt::id_type id) {
            const std::vector<ComponentType>& types = ComponentTypes::GetAll();
            bool isSaved = std::find(std::begin(savedElsewhere), std::end(savedElsewhere), id) != std::end(savedElsewhere) ||
                           std::any_of(types.begin(), types.end(), [id](const ComponentType& type) { return type.ID == id; });
            missing += !isSaved && !(forgets && forgets->ForgetsUnregistered(id));
        });

        if (missing > 0)
            LOG_WRN("[Scene] %s has %zu components that aren't registered, so they aren't saved\n", entity.GetName().c_str(), missing);
    }

    static UnknownComponents& GetUnknown(Entity entity) {
        if (!entity.HasComponent<UnknownComponents>())
            entity.AddComponent<UnknownComponents>();

        return entity.GetComponent<UnknownComponents>();
    }

    static void SaveType(Entity entity, YAML::Node& saved) {
        if (entity.HasComponent<UnknownComponents>() && !GetUnknown(entity).EntityType.empty())
            saved[Str::Type] = GetUnknown(entity).EntityType;
        if (!entity.HasComponent<EntityClassComponent>())
            return;

        std::string name = EntityTypes::GetName(entity.GetComponent<EntityClassComponent>().Class);
        if (name.empty())
            LOG_WRN("[Scene] The type of %s isn't registered, so it is saved as a plain entity. Call RegisterTypes with it at the start\n", entity.GetName().c_str());
        else
            saved[Str::Type] = name;
    }

    static void LoadType(Entity entity, const std::string& name) {
        if (name.empty())
            return;

        if (entt::id_type type = EntityTypes::Find(name)) {
            entity.AddComponent<EntityClassComponent>(type);
            return;
        }

        LOG_ERR("[Scene] The type %s of %s isn't registered, so it is a plain entity\n", name.c_str(), entity.GetName().c_str());
        GetUnknown(entity).EntityType = name;
    }

    YAML::Node SceneSerializer::SaveEntity(Entity entity, const EntityFilter* filter) {
        YAML::Node saved;
        saved[Str::Name] = entity.GetName();
        saved[Str::Id] = entity.GetComponent<IdentityComponent>().ID.ToString();
        SaveType(entity, saved);

        YAML::Node components;
        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (!type.Has(entity) || (filter && !filter->KeepsComponent(entity, type)))
                continue;

            YAML::Node data;
            if (type.Save)
                type.Save(entity, data);
            components[type.Name] = data;
        }

        if (entity.HasComponent<UnknownComponents>()) {
            for (const auto& [name, data] : entity.GetComponent<UnknownComponents>().DataByName)
                components[name] = data;
        }
        saved[Str::Components] = components;

        if (!filter || !entity.HasComponent<PersistentComponent>())
            WarnAboutUnregistered(entity);

        if (entity.HasComponent<ChildrenComponent>()) {
            for (Entity child : entity.GetComponent<ChildrenComponent>().Children) {
                if (child.IsValid() && (!filter || filter->KeepsChild(child)))
                    saved[Str::Children].push_back(SaveEntity(child, filter));
            }
        }

        return saved;
    }

    void SceneSerializer::Serialize(Scene& scene, YAML::Node& data) {
        data[Str::ClearColor] = scene.m_RenderPass->GetSpecification().ClearColor;
        for (const AssetRef<Material>& effect : scene.m_PostEffects)
            data[Str::PostEffects].push_back(effect);

        // The view lists newest first, and entities draw in creation order
        auto roots = scene.m_Registry.view<RootEntityComponent>();
        for (auto root = roots.rbegin(); root != roots.rend(); ++root)
            data[Str::Entities].push_back(SaveEntity({ *root, &scene }));
    }

    static bool HasOnlyNames(const YAML::Node& components) {
        return components.IsMap() && std::all_of(components.begin(), components.end(), [](const auto& component) { return component.first.IsScalar(); });
    }

    void SceneSerializer::ThrowIfEntitiesBroken(const YAML::Node& entities) {
        if (IsMissing(entities))
            return;
        if (!entities.IsSequence())
            throw YAML::RepresentationException(entities.Mark(), LogStr::EntitiesNotAList);

        for (const YAML::Node& entity : entities) {
            if (!entity.IsMap())
                throw YAML::RepresentationException(entity.Mark(), LogStr::EntityNotAMap);

            const YAML::Node components = entity[Str::Components];
            if (!IsMissing(components) && !HasOnlyNames(components))
                throw YAML::RepresentationException(components.Mark(), LogStr::ComponentsNotAMap);

            ThrowIfEntitiesBroken(entity[Str::Children]);
        }
    }

    static void CreateEntities(Scene& scene, const YAML::Node& data, Entity parent, std::vector<SavedEntity>& created, std::unordered_set<GUID>& ids, const std::function<Entity(const YAML::Node&)>& create) {
        for (const YAML::Node& saved : data) {
            if (!saved.IsMap()) {
                LOG_ERR("[Scene] An entity is broken, so it is left out\n");
                continue;
            }

            Entity entity = create ? create(saved) : scene.CreateEntity();
            if (parent)
                entity.SetParent(parent);

            entity.SetName(ReadText(saved[Str::Name]));
            LoadType(entity, ReadText(saved[Str::Type]));

            GUID id = GUID::FromString(ReadText(saved[Str::Id]));
            if (id.IsValid() && ids.insert(id).second) {
                entity.GetComponent<IdentityComponent>().ID = id;
                entity.GetComponent<IdentityComponent>().HasSavedID = true;
            } else if (id.IsValid()) {
                LOG_ERR("[Scene] %s has the same ID as another entity, so it gets a new one\n", entity.GetName().c_str());
            }

            created.push_back({ entity, saved });
            CreateEntities(scene, saved[Str::Children], entity, created, ids, create);
        }
    }

    static void LoadComponent(Entity entity, const std::string& name, const YAML::Node& data) {
        const ComponentType* type = ComponentTypes::Find(name);
        if (!type) {
            LOG_ERR("[Scene] The component %s on %s isn't registered, so it does nothing\n", name.c_str(), entity.GetName().c_str());
            GetUnknown(entity).DataByName[name] = YAML::Clone(data);
            return;
        }

        type->Add(entity);
        if (!type->Load)
            return;

        try {
            type->Load(entity, data);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Scene] The component %s on %s is broken: %s\n", name.c_str(), entity.GetName().c_str(), error.what());
        }
    }

    // Every entity exists before any component loads, so components can refer to other entities
    std::vector<Entity> SceneSerializer::AddEntities(Scene& scene, const YAML::Node& entities, const std::function<Entity(const YAML::Node&)>& create) {
        std::unordered_set<GUID> ids;
        for (entt::entity entity : scene.GetView<IdentityComponent>())
            ids.insert(Entity(entity, &scene).GetComponent<IdentityComponent>().ID);

        std::vector<SavedEntity> created;
        CreateEntities(scene, entities, {}, created, ids, create);

        std::vector<Entity> added;
        for (const auto& [entity, saved] : created) {
            added.push_back(entity);
            for (const auto& component : saved[Str::Components])
                LoadComponent(entity, component.first.as<std::string>(), component.second);
        }

        return added;
    }

    Ref<Scene> SceneSerializer::Deserialize(const YAML::Node& data, const Ref<Framebuffer>& target) {
        RenderPassSpecification spec;
        spec.TargetFramebuffer = target;
        spec.ClearColor = data[Str::ClearColor].as<Vec4f>(spec.ClearColor);
        Ref<Scene> scene = CreateRef<Scene>(spec);

        for (const YAML::Node& effect : data[Str::PostEffects])
            scene->AddPostEffect(effect.as<AssetRef<Material>>(AssetRef<Material>()));

        AddEntities(*scene, data[Str::Entities]);

        return scene;
    }
}
