#include "SceneSerializer.h"

#include <algorithm>
#include <map>
#include <unordered_set>
#include <utility>

#include <yaml-cpp/yaml.h>

#include <Graphics/Material.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Scene/ComponentTypes.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace SceneKeys {
        constexpr char ClearColor[]  = "ClearColor";
        constexpr char PostEffects[] = "PostEffects";
        constexpr char Entities[]    = "Entities";
    }

    namespace EntityKeys {
        constexpr char Name[]          = "Name";
        constexpr char ID[]            = "Id";
        constexpr char ScreenOverlay[] = "ScreenOverlay";

        constexpr char Components[]    = "Components";
        constexpr char Children[]      = "Children";
    }

    // Saved again as they were, so a scene can be edited without the game's code
    struct UnknownComponents {
        std::map<std::string, YAML::Node> DataByName;
    };

    using SavedEntity = std::pair<Entity, YAML::Node>;

    void SceneSerializer::WarnAboutUnregistered(Entity entity) {
        static const entt::id_type savedElsewhere[] = {
            entt::type_info<TagComponent>::id(),
            entt::type_info<RootEntityComponent>::id(),
            entt::type_info<ParentEntityComponent>::id(),
            entt::type_info<UnknownComponents>::id()
        };

        size_t missing = 0;
        entity.GetScene()->Registry.visit(entity, [&](entt::id_type id) {
            const std::vector<ComponentType>& types = ComponentTypes::GetAll();
            bool isSaved = std::find(std::begin(savedElsewhere), std::end(savedElsewhere), id) != std::end(savedElsewhere) ||
                           std::any_of(types.begin(), types.end(), [id](const ComponentType& type) { return type.ID == id; });
            missing += !isSaved;
        });

        if (missing > 0)
            LOG_WRN("[Scene] %s has %zu components that aren't registered, so they aren't saved\n", entity.GetComponent<TagComponent>().Tag.c_str(), missing);
    }

    YAML::Node SceneSerializer::SaveEntity(Entity entity) {
        const TagComponent& tag = entity.GetComponent<TagComponent>();

        YAML::Node saved;
        saved[EntityKeys::Name] = tag.Tag;
        saved[EntityKeys::ID] = tag.ID.ToString();
        if (entity.HasComponent<RootEntityComponent>() && entity.GetComponent<RootEntityComponent>().ScreenOverlay)
            saved[EntityKeys::ScreenOverlay] = true;

        YAML::Node components;
        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (!type.Has(entity))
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
        saved[EntityKeys::Components] = components;

        WarnAboutUnregistered(entity);

        if (entity.HasComponent<ParentEntityComponent>()) {
            for (Entity child : entity.GetComponent<ParentEntityComponent>().children) {
                if (child.IsValid())
                    saved[EntityKeys::Children].push_back(SaveEntity(child));
            }
        }

        return saved;
    }

    void SceneSerializer::Serialize(Scene& scene, YAML::Node& data) {
        data[SceneKeys::ClearColor] = scene.m_RenderPass->GetSpecification().ClearColor;
        for (const AssetRef<Material>& effect : scene.m_PostEffects)
            data[SceneKeys::PostEffects].push_back(effect.GetID().ToString());

        // The view lists newest first, and entities draw in creation order
        auto roots = scene.Registry.view<RootEntityComponent>();
        for (auto root = roots.rbegin(); root != roots.rend(); ++root) {
            if (roots.get<RootEntityComponent>(*root).VisibleOutsideRenderer)
                data[SceneKeys::Entities].push_back(SaveEntity({ *root, &scene }));
        }
    }

    static void CreateEntities(Scene& scene, const YAML::Node& data, Entity parent, std::vector<SavedEntity>& created, std::unordered_set<GUID>& ids) {
        for (const YAML::Node& saved : data) {
            Entity entity = scene.CreateEntity(saved[EntityKeys::Name].as<std::string>(""));
            if (parent)
                entity.SetParent(parent);
            else
                entity.GetComponent<RootEntityComponent>().ScreenOverlay = saved[EntityKeys::ScreenOverlay].as<bool>(false);

            TagComponent& tag = entity.GetComponent<TagComponent>();
            GUID id = GUID::FromString(saved[EntityKeys::ID].as<std::string>(""));
            if (id.IsValid() && ids.insert(id).second)
                tag.ID = id;
            else if (id.IsValid())
                LOG_ERR("[Scene] %s has the same ID as another entity, so it gets a new one\n", tag.Tag.c_str());

            created.push_back({ entity, saved });
            CreateEntities(scene, saved[EntityKeys::Children], entity, created, ids);
        }
    }

    static void LoadComponent(Entity entity, const std::string& name, const YAML::Node& data) {
        const std::string& tag = entity.GetComponent<TagComponent>().Tag;

        const ComponentType* type = ComponentTypes::Find(name);
        if (!type) {
            LOG_ERR("[Scene] The component %s on %s isn't registered, so it does nothing\n", name.c_str(), tag.c_str());
            if (!entity.HasComponent<UnknownComponents>())
                entity.AddComponent<UnknownComponents>();
            entity.GetComponent<UnknownComponents>().DataByName[name] = YAML::Clone(data);
            return;
        }

        type->Add(entity);
        if (!type->Load)
            return;

        try {
            type->Load(entity, data);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Scene] The component %s on %s is broken: %s\n", name.c_str(), tag.c_str(), error.what());
        }
    }

    Ref<Scene> SceneSerializer::Deserialize(const YAML::Node& data, const Ref<Framebuffer>& target) {
        RenderPassSpecification spec;
        spec.TargetFramebuffer = target;
        spec.ClearColor = data[SceneKeys::ClearColor].as<Vec4f>(spec.ClearColor);
        Ref<Scene> scene = CreateRef<Scene>(spec);

        for (const YAML::Node& effect : data[SceneKeys::PostEffects])
            scene->AddPostEffect(AssetRef<Material>(GUID::FromString(effect.as<std::string>(""))));

        // Every entity exists before any component loads, so components can refer to other entities
        std::vector<SavedEntity> created;
        std::unordered_set<GUID> ids;
        CreateEntities(*scene, data[SceneKeys::Entities], {}, created, ids);

        for (const auto& [entity, saved] : created) {
            for (const auto& component : saved[EntityKeys::Components])
                LoadComponent(entity, component.first.as<std::string>(), component.second);
        }

        return scene;
    }
}
