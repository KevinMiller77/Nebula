#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

#include <Scene/Entity.h>
#include <Storage/Storage.h>
#include <Utils/GUID.h>
#include <Utils/UsedNames.h>

namespace Thane {
    class Scene;

    struct ComponentType;

    class RememberedEntities {
    public:
        RememberedEntities(Scene& scene, const std::string& sceneName);
        ~RememberedEntities();

        RememberedEntities(const RememberedEntities&) = delete;
        RememberedEntities& operator=(const RememberedEntities&) = delete;

        std::vector<Entity> RestoreEntities();
        void EndBuilding();

        void GiveBackToNew();
        void Store();

    private:
        using ComponentData = std::map<std::string, YAML::Node>;

        struct Remembered {
            Thane::Entity Entity;
            GUID ID;
            std::string Key;
            bool IsAdded;
            bool HasFreedName = false;
            std::string NameElsewhere;

            std::optional<std::string> BuiltIn;
            StorageHome BuiltHome;
            StorageHome Home;
            bool WasRemovedOnReturn = false;

            bool BecameLater = false;
            ComponentData Built;
            YAML::Node BuiltValues;

            ComponentData Unknown;
            std::vector<std::string> UnknownRemoved;
        };

        struct BuiltEntity {
            entt::entity Parent;
            std::set<entt::id_type> Components;
        };

        void OnAdded(entt::registry& registry, entt::entity entity) { m_HasNew = true; }

        bool WasMadeWhilePlaying(Entity entity) const;
        bool IsRemembered(Entity entity) const;
        bool WasMovedFromItsParent(Entity entity) const;
        bool IsStoredInParent(Entity entity) const;
        bool IsStoredWhole(const Remembered& remembered) const;

        GUID FindLastingID(Entity entity);
        bool IsIDTaken(const GUID& id, Entity entity) const;
        void NoteDouble(Entity entity);
        void GiveLastingID(Entity entity);
        void GiveLastingIDs();

        void Remember(Entity entity, const std::string& key, bool isAdded);
        void FreeUnusedNames();
        Entity FindBuiltDouble(Entity entity, const std::string& key) const;
        void FindNew();

        void TakeOutOfParent(Entity entity);
        void TakeOutMoved();
        void KeepHandleFree(Remembered& removed);
        void RemoveGone();
        Entity CreateReturned(const YAML::Node& saved);
        void PutBackIntoParents();

        Storage& GetStorage(const StorageHome& home) const;
        StoredEntities& GetStored(const StorageHome& home) const { return *GetStorage(home).m_Entities; }
        bool WasReset(const StorageHome& home) const { return GetStorage(home).m_ResetCount != m_ResetCounts.at(home); }

        StorageHome FindHome(Entity entity) const;
        std::optional<StorageHome> FindHomeOfChanges(const Remembered& remembered) const;

        std::set<GUID> FindIDsOfEveryScene() const;
        bool IsGone(const Remembered& remembered, const std::set<GUID>& idsOfEveryScene) const;

        void ForgetStored(const Remembered& remembered) const;
        void StoreRemoved(const Remembered& remembered, const StorageHome& home) const;
        void StoreEntity(const Remembered& remembered) const;
        void RenameNumbered(std::string Remembered::* from, std::string Remembered::* to);

        static ComponentData SaveComponents(Entity entity);
        bool WasRemoved(const ComponentType& type, const Remembered& remembered) const;
        YAML::Node FindChanges(const Remembered& remembered) const;
        YAML::Node SaveWhole(Entity entity) const;

        static void GiveBack(Remembered& remembered, const YAML::Node& changes);
        static void GiveBackComponent(Remembered& remembered, const std::string& name, const YAML::Node& changes);

        Scene& m_Scene;
        std::string m_SceneName;

        bool m_IsBuilding = true;
        std::map<entt::entity, BuiltEntity> m_BuiltEntities;
        std::unordered_map<GUID, entt::entity> m_ByLastingID;
        std::map<entt::entity, Entity> m_OwnersOfTakenIDs;

        std::set<entt::entity> m_ReturnedEntities;
        std::vector<YAML::Node> m_WaitForParents;

        std::set<GUID> m_ReturningIDs;
        std::map<GUID, entt::entity> m_FreeHandles;

        bool m_HasNew = true;
        std::set<entt::entity> m_Seen;

        std::set<entt::entity> m_Remembered;
        std::vector<Remembered> m_Entities;
        size_t m_FirstNew = 0;

        UsedNames m_UsedNames;
        std::map<std::string, Entity> m_BuiltByKey;

        std::map<StorageHome, uint32_t> m_ResetCounts;
    };
}
