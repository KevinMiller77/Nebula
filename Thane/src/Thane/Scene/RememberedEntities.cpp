#include "RememberedEntities.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/Components.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Scene.h>
#include <Scene/SceneSerializer.h>
#include <Storage/ChangedFields.h>
#include <Storage/StoredEntities.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Components        );
    Str( RemovedComponents );
    Str( Values            );
    Str( Children          );
    Str( Name              );

    Str( Parent            );
    Str( Id                );

    Str( Transform         );
    Str( Translation       );
    Str( Rotation          );
    Str( Scale             );

    static bool IsOutsideKeepAndForget(const ComponentType& type) {
        return type.ID == entt::type_info<PersistentComponent>::id() || type.ID == entt::type_info<NativeScriptComponent>::id();
    }

    static bool IsKept(const ComponentType& type, Entity entity) {
        return !IsOutsideKeepAndForget(type) && type.Has(entity) && entity.GetComponent<PersistentComponent>().Keeps(type.Name);
    }

    static void SavePlace(const TransformComponent& place, YAML::Node transform) {
        transform[Str::Translation] = place.Translation;
        transform[Str::Rotation] = place.Rotation;
        transform[Str::Scale] = place.Scale;
    }

    static YAML::Node SaveComponent(const ComponentType& type, Entity entity) {
        YAML::Node data;
        if (type.Save)
            type.Save(entity, data);

        return YAML::Clone(data);
    }

    RememberedEntities::RememberedEntities(Scene& scene, const std::string& sceneName)
        : m_Scene(scene), m_SceneName(sceneName) {
        for (Reach reach : { Reach::EveryScene, Reach::ThisScene }) {
            for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile })
                m_ResetCounts[{ reach, lifetime }] = GetStorage({ reach, lifetime }).m_ResetCount;
        }

        scene.m_Registry.on_construct<PersistentComponent>().connect<&RememberedEntities::OnAdded>(*this);
    }

    RememberedEntities::~RememberedEntities() {
        m_Scene.m_Registry.on_construct<PersistentComponent>().disconnect<&RememberedEntities::OnAdded>(*this);
    }

    Storage& RememberedEntities::GetStorage(const StorageHome& home) const {
        return home.Reach == Reach::EveryScene ? Storage::Get(home.Lifetime) : Storage::GetForScene(m_SceneName, home.Lifetime);
    }

    bool RememberedEntities::WasMadeWhilePlaying(Entity entity) const {
        return m_ReturnedEntities.count(entity) > 0 || (!m_IsBuilding && m_BuiltEntities.count(entity) == 0);
    }

    bool RememberedEntities::IsRemembered(Entity entity) const {
        return m_BuiltHomes.count(entity) > 0 && entity.HasComponent<PersistentComponent>();
    }

    bool RememberedEntities::WasMovedFromItsParent(Entity entity) const {
        auto built = m_BuiltEntities.find(entity);
        return !WasMadeWhilePlaying(entity) && built != m_BuiltEntities.end() && built->second.Parent != entity.GetParent();
    }

    // Its scene doesn't build it, or builds it somewhere else, or no longer builds what it is in
    bool RememberedEntities::IsStoredWhole(Entity entity) const {
        const StorageHome& builtHome = m_BuiltHomes.at(entity);
        if (WasMadeWhilePlaying(entity) || WasMovedFromItsParent(entity) || builtHome.Reach == Reach::EveryScene || entity.GetComponent<PersistentComponent>().GetHome() != builtHome)
            return true;

        for (auto built = m_BuiltEntities.find(entity); built != m_BuiltEntities.end(); built = m_BuiltEntities.find(built->second.Parent)) {
            Entity parent(built->second.Parent, &m_Scene);
            if (IsRemembered(parent))
                return IsStoredWhole(parent);
            if (m_BuiltHomes.count(parent) > 0 && !parent.IsValid())
                return true;
        }

        return false;
    }

    // Unless it is kept for another time, or goes to the next scene and its parent doesn't
    bool RememberedEntities::IsStoredInParent(Entity entity) const {
        const StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        Entity child = entity;
        for (Entity parent = entity.GetParent(); parent; parent = parent.GetParent()) {
            if (!IsRemembered(child) && WasMovedFromItsParent(child))
                return false;
            if (IsRemembered(parent)) {
                const StorageHome parentHome = FindHome(parent);
                return IsStoredWhole(parent) && parentHome.Lifetime == home.Lifetime && (home.Reach == Reach::ThisScene || parentHome.Reach == Reach::EveryScene);
            }

            child = parent;
        }

        return false;
    }

    static bool IsOfEveryScene(Entity entity) {
        return entity.HasComponent<PersistentComponent>() && entity.GetComponent<PersistentComponent>().Reach == Reach::EveryScene;
    }

    static const std::string& GetKeptName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : entity.GetName();
    }

    // The name the game gave it, without a number
    static const std::string& GetEntityName(Entity entity) {
        return entity.GetComponent<IdentityComponent>().WantedName;
    }

    // Without the number it got, because who else is there isn't the same at each visit
    static const std::string& GetWantedName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : GetEntityName(entity);
    }

    // One of every scene has the same ID in all of them. Others with the same name differ by their scene and parent
    GUID RememberedEntities::FindLastingID(Entity entity) {
        const std::string& name = GetWantedName(entity);
        if (IsOfEveryScene(entity))
            return GUID::FromName("", name);

        Entity parent = entity.GetParent();
        if (!parent)
            return GUID::FromName(m_SceneName, name);

        GiveLastingID(parent);
        return GUID::FromName(parent.GetComponent<IdentityComponent>().ID.ToString(), name);
    }

    // Of one scene also when it is gone, or the next one with its name would get its ID
    bool RememberedEntities::IsIDTaken(const GUID& id, Entity entity) const {
        auto same = m_ByLastingID.find(id);
        return same != m_ByLastingID.end() && (!IsOfEveryScene(entity) || m_Scene.m_Registry.valid(same->second));
    }

    // Two that the scene builds with one persistent name. Only one of them can be kept
    void RememberedEntities::NoteDouble(Entity entity) {
        auto same = m_ByLastingID.find(entity.GetComponent<IdentityComponent>().ID);
        if (same == m_ByLastingID.end() || !entity.HasComponent<PersistentComponent>() || entity.GetComponent<PersistentComponent>().Name.empty())
            return;

        Entity other(same->second, &m_Scene);
        if (other.IsValid() && other.HasComponent<PersistentComponent>())
            m_OwnersOfTakenIDs[entity] = other;
    }

    // Those with one name and place get IDs in the order in which they are built
    void RememberedEntities::GiveLastingID(Entity entity) {
        auto& identity = entity.GetComponent<IdentityComponent>();
        auto known = m_ByLastingID.find(identity.ID);
        if (m_ReturnedEntities.count(entity) > 0 || (known != m_ByLastingID.end() && known->second == entity))
            return;

        if (!identity.HasSavedID || IsOfEveryScene(entity)) {
            identity.ID = FindLastingID(entity);
            NoteDouble(entity);
            while (IsIDTaken(identity.ID, entity))
                identity.ID = GUID::FromName(identity.ID.ToString(), GetWantedName(entity));
        }

        m_ByLastingID[identity.ID] = entity;
    }

    // Those that are kept go first, because only one can have an ID
    void RememberedEntities::GiveLastingIDs() {
        auto persistent = m_Scene.GetView<PersistentComponent>();
        for (auto handle = persistent.rbegin(); handle != persistent.rend(); ++handle)
            GiveLastingID({ *handle, &m_Scene });

        auto all = m_Scene.GetView<IdentityComponent>();
        for (auto handle = all.rbegin(); handle != all.rend(); ++handle)
            GiveLastingID({ *handle, &m_Scene });
    }

    void RememberedEntities::Remember(Entity entity, const std::string& key, bool isAdded) {
        const StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        if (!isAdded)
            m_BuiltByKey[key] = entity;

        auto& builtIn = entity.GetComponent<PersistentComponent>().m_BuiltIn;
        const bool joinedLater = !isAdded && !m_IsBuilding, isOfEveryScene = home.Reach == Reach::EveryScene && !joinedLater;
        if (!isAdded || (isOfEveryScene && m_ReturnedEntities.count(entity) == 0))
            builtIn = isOfEveryScene ? "" : m_SceneName;

        m_UsedNames.Add(GetKeptName(entity));
        m_BuiltHomes[entity] = home;
        m_Entities.push_back({ .Entity = entity, .ID = entity.GetComponent<IdentityComponent>().ID, .Key = key, .IsAdded = isAdded, .BuiltIn = builtIn, .BuiltHome = home });
    }

    // Something made during play is gone for good. What the scene builds is there again in a new playthrough
    void RememberedEntities::FreeUnusedNames() {
        for (Remembered& remembered : m_Entities) {
            if (remembered.IsAdded && !remembered.HasFreedName && !remembered.Entity.IsValid()) {
                m_UsedNames.Remove(remembered.Key);
                remembered.HasFreedName = true;
            }
        }
    }

    // The scene built it before, with the same persistent name or the same place and name
    Entity RememberedEntities::FindBuiltDouble(Entity entity, const std::string& key) const {
        auto sameID = m_OwnersOfTakenIDs.find(entity);
        if (sameID != m_OwnersOfTakenIDs.end())
            return sameID->second;

        auto sameKey = m_BuiltByKey.find(key);
        return sameKey != m_BuiltByKey.end() ? sameKey->second : Entity();
    }

    void RememberedEntities::FindNew() {
        if (!std::exchange(m_HasNew, false))
            return;

        FreeUnusedNames();

        std::vector<Entity> found;
        auto view = m_Scene.GetView<PersistentComponent>();
        for (auto handle = view.rbegin(); handle != view.rend(); ++handle) {
            if (m_Seen.insert(*handle).second)
                found.push_back({ *handle, &m_Scene });
        }

        for (Entity entity : found) {
            std::string& ownName = entity.GetComponent<PersistentComponent>().Name;
            if (ownName.empty() && entity.HasDefaultName()) {
                LOG_ERR("[Storage] %s in %s needs a name, so it isn't kept\n", entity.GetName().c_str(), m_SceneName.c_str());
                continue;
            }

            const bool isAdded = WasMadeWhilePlaying(entity);
            const std::string wantedName = GetKeptName(entity);
            if (isAdded)
                ownName = m_UsedNames.FindFree(wantedName, "");
            if (isAdded && IsOfEveryScene(entity))
                GiveLastingID(entity);

            const std::string key = ownName.empty() ? entity.GetComponent<IdentityComponent>().ID.ToString() : ownName;
            Entity same = isAdded ? Entity() : FindBuiltDouble(entity, key);
            if (same && same.IsValid())
                LOG_ERR("[Storage] %s and %s in %s are both kept as %s, so the second one isn't kept\n", same.GetName().c_str(), entity.GetName().c_str(), m_SceneName.c_str(), GetKeptName(entity).c_str());
            else
                Remember(entity, key, isAdded);

            if (m_ReturnedEntities.count(entity) > 0 && ownName != wantedName)
                m_Entities.back().NameElsewhere = wantedName;
        }
    }

    static void AddIDs(const YAML::Node& entity, std::set<GUID>& ids) {
        ids.insert(GUID::FromString(ReadText(entity[Str::Id])));
        for (const YAML::Node& child : entity[Str::Children])
            AddIDs(child, ids);
    }

    std::map<GUID, entt::entity> RememberedEntities::RemoveBuilt(const std::set<GUID>& ids) {
        std::map<GUID, entt::entity> removed;
        for (const GUID& id : ids) {
            auto built = m_ByLastingID.find(id);
            if (built != m_ByLastingID.end() && built->second != entt::null)
                removed[id] = std::exchange(built->second, entt::null);
        }

        for (const auto& [id, handle] : removed)
            m_Scene.RemoveEntity({ handle, &m_Scene });

        return removed;
    }

    static bool IsPartOfTree(Entity entity, Entity root) {
        for (Entity parent = entity; parent; parent = parent.GetParent()) {
            if (parent == root)
                return true;
        }

        return false;
    }

    static void PutBackIntoParent(Entity entity, Entity parent, const YAML::Node& saved) {
        if (IsPartOfTree(parent, entity)) {
            LOG_ERR("[Storage] %s can't be in %s again, because that is in it now\n", entity.GetName().c_str(), parent.GetName().c_str());
            return;
        }

        const TransformComponent inWorld = entity.GetComponent<TransformComponent>();
        try {
            if (saved[Str::Parent][Str::Transform])
                ComponentTypes::Find(Str::Transform)->Load(entity, saved[Str::Parent][Str::Transform]);
        } catch (const YAML::Exception&) {
            entity.GetComponent<TransformComponent>() = inWorld;
            throw;
        }

        entity.SetParent(parent);
        entity.SetName(ReadText(saved[Str::Name]));
    }

    // A parent that isn't here yet may be made in SceneEntered. One that isn't here any more leaves it where it stood in the world
    void RememberedEntities::PutBackIntoParents() {
        if (m_WaitForParents.empty())
            return;

        std::unordered_map<GUID, Entity> entityByID;
        for (entt::entity handle : m_Scene.GetView<IdentityComponent>())
            entityByID[Entity(handle, &m_Scene).GetComponent<IdentityComponent>().ID] = { handle, &m_Scene };

        for (const YAML::Node& saved : std::exchange(m_WaitForParents, {})) {
            try {
                Entity entity = entityByID[GUID::FromString(ReadText(saved[Str::Id]))];
                Entity parent = entityByID[GUID::FromString(ReadText(saved[Str::Parent][Str::Id]))];
                if (!parent)
                    m_WaitForParents.push_back(saved);
                else if (entity && !entity.GetParent())
                    PutBackIntoParent(entity, parent, saved);
            } catch (const YAML::Exception& error) {
                LOG_ERR("[Storage] The parent of %s is broken: %s\n", ReadText(saved[Str::Name]).c_str(), error.what());
            }
        }
    }

    RememberedEntities::ComponentData RememberedEntities::SaveComponents(Entity entity) {
        ComponentData components;
        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (IsKept(type, entity))
                components[type.Name] = SaveComponent(type, entity);
        }

        return components;
    }

    // What is gone or replaced goes first, so the names of what comes back are free. Those that come along are next, so they keep their names.
    // One that comes back gets the handle of the one it replaces, so what the scene builds still links to it, such as a camera
    std::vector<Entity> RememberedEntities::RestoreEntities() {
        YAML::Node entities;
        std::set<GUID> gone, returning;
        for (auto home = m_ResetCounts.rbegin(); home != m_ResetCounts.rend(); ++home) {
            const StoredEntities& stored = GetStored(home->first);
            for (const YAML::Node& entity : stored.Added) {
                entities.push_back(entity);
                AddIDs(entity, returning);
            }

            for (const std::string& id : stored.Removed)
                gone.insert(GUID::FromString(id));
        }

        GiveLastingIDs();
        gone.insert(returning.begin(), returning.end());

        std::map<GUID, entt::entity> freeHandles;
        for (const auto& [id, handle] : RemoveBuilt(gone)) {
            if (returning.count(id) > 0)
                freeHandles[id] = m_Scene.m_Registry.create(handle);
        }

        auto create = [&](const YAML::Node& saved) {
            auto free = freeHandles.extract(GUID::FromString(ReadText(saved[Str::Id])));
            return free ? m_Scene.CreateEntityAt(free.mapped(), "") : m_Scene.CreateEntity();
        };

        std::vector<Entity> arrived;
        for (Entity returned : SceneSerializer::AddEntities(m_Scene, entities, create)) {
            m_ReturnedEntities.insert(returned);
            bool isArrival = !returned.GetParent() && IsOfEveryScene(returned);
            if (isArrival)
                arrived.push_back(returned);
        }

        GiveBackToNew();

        std::copy_if(entities.begin(), entities.end(), std::back_inserter(m_WaitForParents), [](const YAML::Node& saved) { return (bool)saved[Str::Parent]; });
        PutBackIntoParents();

        return arrived;
    }

    // What the game makes in SceneEntered counts as built. One of every scene that died is wanted again, but not one that waits in another scene
    void RememberedEntities::RestoreBuilt() {
        std::set<GUID> gone;
        for (entt::entity returned : m_ReturnedEntities) {
            if (Entity entity(returned, &m_Scene); entity.IsValid())
                gone.insert(entity.GetComponent<IdentityComponent>().ID);
        }

        for (const auto& [home, resetCount] : m_ResetCounts) {
            for (const std::string& id : GetStored(home).Removed) {
                if (home.Reach == Reach::ThisScene || Storage::IsWaitingInAScene(id))
                    gone.insert(GUID::FromString(id));
            }
        }

        GiveLastingIDs();
        RemoveBuilt(gone);
        GiveBackToNew();
        PutBackIntoParents();
    }

    void RememberedEntities::EndBuilding() {
        RestoreBuilt();

        m_IsBuilding = false;
        m_Scene.m_Registry.each([this](entt::entity entity) {
            BuiltEntity& built = m_BuiltEntities.try_emplace(entity, BuiltEntity { Entity(entity, &m_Scene).GetParent(), GetEntityName({ entity, &m_Scene }) }).first->second;
            m_Scene.m_Registry.visit(entity, [&](entt::id_type id) { built.Components.insert(id); });
        });
    }

    // All of them are looked at before one is changed, because they can link to each other
    void RememberedEntities::GiveBackToNew() {
        FindNew();

        std::vector<Remembered*> built;
        for (size_t i = std::exchange(m_FirstNew, m_Entities.size()); i < m_Entities.size(); i++) {
            Entity entity = m_Entities[i].Entity;
            if (!entity.IsValid())
                continue;

            const auto& persistent = entity.GetComponent<PersistentComponent>();
            if (persistent.KeepsUnlisted())
                SceneSerializer::WarnAboutUnregistered(entity, &persistent);
            if (!m_Entities[i].IsAdded)
                built.push_back(&m_Entities[i]);
        }

        for (Remembered* remembered : built) {
            remembered->BecameLater = !m_IsBuilding;
            if (m_IsBuilding)
                remembered->Built = SaveComponents(remembered->Entity);
            remembered->BuiltName = m_IsBuilding ? GetEntityName(remembered->Entity) : m_BuiltEntities.at(remembered->Entity).Name;
            remembered->BuiltValues = m_IsBuilding ? remembered->Entity.GetComponent<PersistentComponent>().GetValues().Save() : Variables().Save();
        }

        GiveBackNames(built);
        for (Remembered* remembered : built) {
            const StoredEntities& stored = GetStored(remembered->BuiltHome);
            auto changes = stored.Changed.find(remembered->Key);
            if (changes != stored.Changed.end())
                GiveBack(*remembered, changes->second);
        }
    }

    // All of them let go of their names first, because one can have the old name of another
    void RememberedEntities::GiveBackNames(const std::vector<Remembered*>& built) const {
        std::vector<std::pair<Entity, std::string>> renamed;
        for (const Remembered* remembered : built) {
            const StoredEntities& stored = GetStored(remembered->BuiltHome);
            auto changes = stored.Changed.find(remembered->Key);
            const std::string name = changes != stored.Changed.end() && changes->second.IsMap() ? ReadText(changes->second[Str::Name]) : "";
            if (!name.empty())
                renamed.push_back({ remembered->Entity, name });
        }

        for (auto& [entity, name] : renamed)
            entity.SetName("");
        for (auto& [entity, name] : renamed)
            entity.SetName(name);
    }

    void RememberedEntities::GiveBack(Remembered& remembered, const YAML::Node& changes) {
        try {
            for (const auto& component : changes[Str::Components])
                GiveBackComponent(remembered, component.first.Scalar(), component.second);

            for (const YAML::Node& name : changes[Str::RemovedComponents]) {
                const ComponentType* type = ComponentTypes::Find(ReadText(name));
                if (!type)
                    remembered.UnknownRemoved.push_back(ReadText(name));
                else if (IsKept(*type, remembered.Entity))
                    type->Remove(remembered.Entity);
            }

            if (changes[Str::Values])
                remembered.Entity.GetComponent<PersistentComponent>().GetValues() = Variables::Load(changes[Str::Values]);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] What is stored about %s is broken: %s\n", remembered.Key.c_str(), error.what());
        }
    }

    void RememberedEntities::GiveBackComponent(Remembered& remembered, const std::string& name, const YAML::Node& changes) {
        const ComponentType* type = ComponentTypes::Find(name);
        if (!type) {
            remembered.Unknown[name] = changes;
            return;
        }

        Entity entity = remembered.Entity;
        if (!entity.GetComponent<PersistentComponent>().Keeps(name))
            return;

        auto built = remembered.Built.find(name);
        bool wasBuilt = built != remembered.Built.end();
        bool wasThere = type->Has(entity);
        const YAML::Node before = wasThere ? SaveComponent(*type, entity) : YAML::Node();
        if (HasMissingField(changes))
            type->Reset(entity);

        type->Add(entity);
        if (!type->Load)
            return;

        try {
            type->Load(entity, wasBuilt ? ApplyChangedFields(built->second, changes) : changes);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] The component %s of %s is broken, so it is as built: %s\n", name.c_str(), remembered.Key.c_str(), error.what());
            if (wasThere)
                type->Load(entity, before);
            else
                type->Remove(entity);
        }
    }

    // Nobody knows how the scene built one that became persistent later, but which components it had is known
    bool RememberedEntities::WasRemoved(const ComponentType& type, const Remembered& remembered) const {
        if (type.Has(remembered.Entity))
            return false;
        if (!remembered.BecameLater)
            return remembered.Built.count(type.Name) > 0;

        const bool canBeKept = !IsOutsideKeepAndForget(type) && remembered.Entity.GetComponent<PersistentComponent>().Keeps(type.Name);
        return canBeKept && m_BuiltEntities.at(remembered.Entity).Components.count(type.ID) > 0;
    }

    YAML::Node RememberedEntities::FindChanges(const Remembered& remembered) const {
        const ComponentData components = SaveComponents(remembered.Entity);

        YAML::Node changes(YAML::NodeType::Map);
        if (GetEntityName(remembered.Entity) != remembered.BuiltName)
            changes[Str::Name] = GetEntityName(remembered.Entity);

        for (const auto& [name, data] : components) {
            auto built = remembered.Built.find(name);
            if (built == remembered.Built.end())
                changes[Str::Components][name] = data;
            else if (std::optional<YAML::Node> fields = FindChangedFields(built->second, data))
                changes[Str::Components][name] = *fields;
        }

        for (const auto& [name, data] : remembered.Unknown)
            changes[Str::Components][name] = data;
        for (const std::string& name : remembered.UnknownRemoved)
            changes[Str::RemovedComponents].push_back(name);

        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (WasRemoved(type, remembered))
                changes[Str::RemovedComponents].push_back(type.Name);
        }

        YAML::Node values = remembered.Entity.GetComponent<PersistentComponent>().GetValues().Save();
        if (FindChangedFields(remembered.BuiltValues, values))
            changes[Str::Values] = values;

        return changes;
    }

    // It goes back into a parent that is kept, unless it comes along. Without one, it is where it stood in the world
    YAML::Node RememberedEntities::SaveWhole(Entity entity) const {
        EntityFilter filter;
        filter.KeepsChild = [this](Entity child) { return IsRemembered(child) ? IsStoredInParent(child) : !WasMovedFromItsParent(child); };
        filter.KeepsComponent = [](Entity part, const ComponentType& type) {
            return IsOutsideKeepAndForget(type) || !part.HasComponent<PersistentComponent>() || part.GetComponent<PersistentComponent>().Keeps(type.Name);
        };

        YAML::Node saved = SceneSerializer::SaveEntity(entity, &filter);
        YAML::Node transform = saved[Str::Components][Str::Transform];

        Entity parent = entity.GetParent();
        if (parent && IsRemembered(parent) && !IsOfEveryScene(entity)) {
            saved[Str::Parent][Str::Id] = parent.GetComponent<IdentityComponent>().ID.ToString();
            if (transform)
                saved[Str::Parent][Str::Transform] = YAML::Clone(transform);
        }

        if (transform)
            SavePlace(entity.GetWorldTransform(), transform);

        return saved;
    }

    // One that is inside something else goes where the outermost one goes
    StorageHome RememberedEntities::FindHome(Entity entity) const {
        StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        for (Entity parent = entity.GetParent(); parent && IsStoredInParent(entity); parent = parent.GetParent()) {
            if (IsRemembered(parent)) {
                entity = parent;
                home.Reach = parent.GetComponent<PersistentComponent>().Reach;
            }
        }

        return home;
    }

    void RememberedEntities::ForgetStored(const Remembered& remembered) const {
        for (const auto& [home, resetCount] : m_ResetCounts) {
            if (WasReset(home))
                continue;

            GetStored(home).Changed.erase(remembered.Key);
            GetStored(home).Removed.erase(remembered.ID.ToString());
        }
    }

    // Only the scene that builds it has to know that it doesn't any more, wherever it is now
    void RememberedEntities::StoreRemoved(const Remembered& remembered, const StorageHome& home) const {
        if (!remembered.BuiltIn)
            return;

        const bool isBuiltHere = *remembered.BuiltIn == m_SceneName, isBuiltEverywhere = remembered.BuiltIn->empty();
        if ((isBuiltHere || isBuiltEverywhere) && WasReset({ isBuiltHere ? Reach::ThisScene : Reach::EveryScene, home.Lifetime }))
            return;

        Storage& storage = isBuiltEverywhere ? Storage::Get(home.Lifetime) : Storage::GetForScene(*remembered.BuiltIn, home.Lifetime);
        storage.m_Entities->Removed.insert(remembered.ID.ToString());
    }

    // What changed, while its scene builds it where it is. Everything else is stored whole, and isn't built again
    void RememberedEntities::StoreEntity(const Remembered& remembered) const {
        if (!remembered.IsAdded)
            ForgetStored(remembered);

        const Entity entity = remembered.Entity;
        const bool isRemembered = IsRemembered(entity);
        const StorageHome home = isRemembered ? FindHome(entity) : remembered.BuiltHome;
        if (WasReset(home) || (entity.IsValid() && !isRemembered))
            return;

        if (isRemembered && !IsStoredWhole(entity)) {
            YAML::Node changes = FindChanges(remembered);
            if (changes.size() > 0)
                GetStored(home).Changed[remembered.Key] = changes;
            return;
        }

        if (isRemembered && !IsStoredInParent(entity))
            GetStored(home).Added.push_back(SaveWhole(entity));
        if (!isRemembered || home.Reach == Reach::ThisScene)
            StoreRemoved(remembered, home);
    }

    // One that got a number, because another one here has its name, has its own name again elsewhere
    void RememberedEntities::RenameNumbered(std::string Remembered::* from, std::string Remembered::* to) {
        for (Remembered& remembered : m_Entities) {
            if (remembered.NameElsewhere.empty() || !remembered.Entity.IsValid() || !remembered.Entity.HasComponent<PersistentComponent>())
                continue;

            std::string& name = remembered.Entity.GetComponent<PersistentComponent>().Name;
            if (name == remembered.*from)
                name = remembered.*to;
        }
    }

    void RememberedEntities::Store() {
        if (m_IsBuilding)
            RestoreBuilt();
        else
            GiveBackToNew();

        RenameNumbered(&Remembered::Key, &Remembered::NameElsewhere);

        for (const auto& [home, resetCount] : m_ResetCounts) {
            if (!WasReset(home))
                GetStored(home).Added.clear();
        }

        for (const Remembered& remembered : m_Entities)
            StoreEntity(remembered);

        RenameNumbered(&Remembered::NameElsewhere, &Remembered::Key);
    }
}
