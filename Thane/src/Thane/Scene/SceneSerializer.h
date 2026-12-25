#pragma once

#include <functional>
#include <vector>

#include <Core/Ref.h>
#include <Scene/Scene.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class PersistentComponent;
    struct ComponentType;

    struct EntityFilter {
        std::function<bool(Entity)> KeepsChild;
        std::function<bool(Entity, const ComponentType&)> KeepsComponent;
    };

    class SceneSerializer {
    public:
        static void Serialize(Scene& scene, YAML::Node& data);
        static Ref<Scene> Deserialize(const YAML::Node& data, const Ref<Framebuffer>& target = nullptr);

        static YAML::Node SaveEntity(Entity entity, const EntityFilter* filter = nullptr);
        static std::vector<Entity> AddEntities(Scene& scene, const YAML::Node& entities, const std::function<Entity(const YAML::Node&)>& create = nullptr);

        static void ThrowIfEntitiesBroken(const YAML::Node& entities);
        static void WarnAboutUnregistered(Entity entity, const PersistentComponent* forgets = nullptr);
    };
}
