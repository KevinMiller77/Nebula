#pragma once

#include <Core/Ref.h>
#include <Scene/Scene.h>

namespace YAML {
    class Node;
}

namespace Thane {
    class PersistentComponent;

    class SceneSerializer {
    public:
        static void Serialize(Scene& scene, YAML::Node& data);
        static Ref<Scene> Deserialize(const YAML::Node& data, const Ref<Framebuffer>& target = nullptr);

        static void ThrowIfEntitiesBroken(const YAML::Node& entities);
        static void WarnAboutUnregistered(Entity entity, const PersistentComponent* forgets = nullptr);

    private:
        static YAML::Node SaveEntity(Entity entity);
    };
}
