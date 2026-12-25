#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

#include <Scene/Entity.h>
#include <Storage/Storage.h>

namespace Thane {
    class Scene;

    class RememberedEntities {
    public:
        RememberedEntities(Scene& scene, const std::string& sceneName, bool hasFixedIDs);

        RememberedEntities(const RememberedEntities&) = delete;
        RememberedEntities& operator=(const RememberedEntities&) = delete;

        void GiveBackToNew();
        void Store();

    private:
        using ComponentData = std::map<std::string, YAML::Node>;

        struct Remembered {
            Thane::Entity Entity;
            std::string Key;
            Thane::Lifetime Lifetime;

            ComponentData Built;
            YAML::Node BuiltValues;

            ComponentData Unknown;
            std::vector<std::string> UnknownRemoved;
        };

        void OnAdded(entt::registry& registry, entt::entity entity) { m_HasNew = true; }

        std::string FindKey(Entity entity) const;
        std::vector<Remembered> FindNew();

        StoredEntities& GetStored(Lifetime lifetime) const;

        static ComponentData SaveComponents(Entity entity);
        static YAML::Node FindChanges(const Remembered& remembered);

        static void GiveBack(Remembered& remembered, const YAML::Node& changes);
        static void GiveBackComponent(Remembered& remembered, const std::string& name, const YAML::Node& changes);

        Scene& m_Scene;
        std::string m_SceneName;
        bool m_HasFixedIDs;

        bool m_HasNew = true;
        std::set<entt::entity> m_Seen;

        std::vector<Remembered> m_Entities;
        std::map<std::string, Entity> m_BuiltByKey;
        std::map<Lifetime, uint32_t> m_ResetCounts;
    };
}
