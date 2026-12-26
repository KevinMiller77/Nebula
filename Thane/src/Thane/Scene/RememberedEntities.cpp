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
    Str( Persistent        );
    Str( Name              );

    Str( Parent            );
    Str( Id                );

    Str( TakenOut          );
    Str( HasNewHome        );

    Str( Transform         );
    Str( Translation       );
    Str( Rotation          );
    Str( Scale             );

    static constexpr Lifetime s_Lifetimes[] = { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile };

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

    static bool IsMarked(const YAML::Node& changes, const char* mark) {
        return changes.IsMap() && changes[mark].as<bool>(false);
    }

    RememberedEntities::RememberedEntities(Scene& scene, const std::string& sceneName)
        : m_Scene(scene), m_SceneName(sceneName) {
        for (Reach reach : { Reach::EveryScene, Reach::ThisScene }) {
            for (Lifetime lifetime : s_Lifetimes)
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
        return m_Remembered.count(entity) > 0 && entity.HasComponent<PersistentComponent>();
    }

    // The scene builds it somewhere else again
    bool RememberedEntities::WasMovedFromItsParent(Entity entity) const {
        auto built = m_BuiltEntities.find(entity);
        return !WasMadeWhilePlaying(entity) && built != m_BuiltEntities.end() && built->second.Parent != entity.GetParent();
    }

    bool RememberedEntities::IsStoredInParent(Entity entity) const {
        const StorageHome home = entity.GetComponent<PersistentComponent>().GetHome();
        Entity child = entity;
        for (Entity parent = entity.GetParent(); parent; parent = parent.GetParent()) {
            if (!IsRemembered(child) && WasMovedFromItsParent(child))
                return false;

            child = parent;
            if (!IsRemembered(parent))
                continue;

            const StorageHome parentHome = parent.GetComponent<PersistentComponent>().GetHome();
            if (parentHome.Lifetime != home.Lifetime)
                return false;
            if (parentHome.Reach == Reach::EveryScene || (WasMadeWhilePlaying(parent) && home.Reach == Reach::ThisScene))
                return true;
        }

        return false;
    }

    bool RememberedEntities::IsStoredWhole(const Remembered& remembered) const {
        return remembered.IsAdded || remembered.Entity.GetComponent<PersistentComponent>().Reach == Reach::EveryScene || IsStoredInParent(remembered.Entity);
    }

    static bool IsOfEveryScene(Entity entity) {
        return entity.HasComponent<PersistentComponent>() && entity.GetComponent<PersistentComponent>().Reach == Reach::EveryScene;
    }

    static const std::string& GetKeptName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : entity.GetName();
    }

    // Without the number it got, because who else is there isn't the same at each visit
    static const std::string& GetWantedName(Entity entity) {
        const bool hasOwnName = entity.HasComponent<PersistentComponent>() && !entity.GetComponent<PersistentComponent>().Name.empty();
        return hasOwnName ? entity.GetComponent<PersistentComponent>().Name : entity.GetComponent<IdentityComponent>().WantedName;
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

    // Those with one name and place get IDs in the order in which they are built
    void RememberedEntities::GiveLastingID(Entity entity) {
        auto& identity = entity.GetComponent<IdentityComponent>();
        auto known = m_ByLastingID.find(identity.ID);
        if (m_ReturnedEntities.count(entity) > 0 || (known != m_ByLastingID.end() && known->second == entity))
            return;

        if (!identity.HasSavedID || IsOfEveryScene(entity)) {
            identity.ID = FindLastingID(entity);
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

    std::string RememberedEntities::FindKey(Entity entity, bool isAdded) const {
        const std::string& name = entity.GetComponent<PersistentComponent>().Name;
        if (!name.empty())
            return name;

        const auto& identity = entity.GetComponent<IdentityComponent>();
        bool isInOneFile = identity.HasSavedID && entity.GetComponent<PersistentComponent>().Reach == Reach::ThisScene;
        if (isInOneFile && !isAdded)
            return identity.ID.ToString();

        return entity.HasDefaultName() ? "" : entity.GetName();
    }

    void RememberedEntities::Remember(Entity entity, const std::string& wantedKey, bool isAdded) {
        auto& persistent = entity.GetComponent<PersistentComponent>();
        std::string key = isAdded ? m_UsedKeys.FindFree(wantedKey, "") : wantedKey;
        if (isAdded || key != entity.GetComponent<IdentityComponent>().ID.ToString())
            persistent.Name = key;

        if (!isAdded)
            m_BuiltByKey[key] = entity;

        m_UsedKeys.Add(key);
        m_Remembered.insert(entity);
        m_Entities.push_back({ .Entity = entity, .Key = key, .IsAdded = isAdded, .BuiltHome = persistent.GetHome(), .Home = persistent.GetHome() });
    }

    // Something made during play is gone for good. What the scene builds is there again in a new playthrough
    void RememberedEntities::FreeUnusedNames() {
        for (Remembered& remembered : m_Entities) {
            if (remembered.IsAdded && !remembered.HasFreedName && !remembered.Entity.IsValid()) {
                m_UsedKeys.Remove(remembered.Key);
                remembered.HasFreedName = true;
            }
        }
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
            bool isAdded = WasMadeWhilePlaying(entity);
            std::string key = FindKey(entity, isAdded);
            Entity same = isAdded ? Entity() : m_BuiltByKey[key];

            if (key.empty())
                LOG_ERR("[Storage] %s in %s needs a name, so it isn't kept\n", entity.GetName().c_str(), m_SceneName.c_str());
            else if (same.IsValid())
                LOG_ERR("[Storage] %s and %s in %s are both kept as %s, so the second one isn't kept\n", same.GetName().c_str(), entity.GetName().c_str(), m_SceneName.c_str(), key.c_str());
            else
                Remember(entity, key, isAdded);
        }
    }

    // It stays where it is in the world
    void RememberedEntities::TakeOutOfParent(Entity entity) {
        TransformComponent place = entity.GetWorldTransform();
        m_BuiltEntities.try_emplace(entity, BuiltEntity { entity.GetParent() });
        entity.ClearParent();

        auto& transform = entity.GetComponent<TransformComponent>();
        transform.Translation = place.Translation;
        transform.Rotation = place.Rotation;
        transform.Scale = place.Scale;
    }

    // Before anything is removed, because its children go with it
    void RememberedEntities::TakeOutMoved() {
        for (size_t i = m_FirstNew; i < m_Entities.size(); i++) {
            const Remembered& remembered = m_Entities[i];
            if (remembered.IsAdded || !remembered.Entity.IsValid() || !remembered.Entity.GetParent())
                continue;

            std::optional<StorageHome> home = FindHomeOfChanges(remembered);
            if (home && IsMarked(GetStored(*home).Changed.at(remembered.Key), Str::TakenOut))
                TakeOutOfParent(remembered.Entity);
        }
    }

    static std::string FindSavedKey(const YAML::Node& entity) {
        const YAML::Node components = entity[Str::Components];
        const YAML::Node persistent = IsMissing(components) ? components : components[Str::Persistent];

        return IsMissing(persistent) || !persistent.IsMap() ? "" : ReadText(persistent[Str::Name]);
    }

    static void AddNames(const YAML::Node& entity, std::set<std::string>& names) {
        names.insert(FindSavedKey(entity));
        for (const YAML::Node& child : entity[Str::Children])
            AddNames(child, names);
    }

    // Those that go from scene to scene, and those that did and wait somewhere or are gone
    std::set<std::string> RememberedEntities::FindKeysOfEveryScene() const {
        std::set<std::string> keys;
        for (Lifetime lifetime : s_Lifetimes) {
            const StoredEntities& everywhere = GetStored({ Reach::EveryScene, lifetime });
            keys.insert(everywhere.Removed.begin(), everywhere.Removed.end());
            for (const YAML::Node& entity : everywhere.Added)
                AddNames(entity, keys);
        }

        return keys;
    }

    // Where this scene keeps what is different: where the scene says, or where the game put it
    std::optional<StorageHome> RememberedEntities::FindHomeOfChanges(const Remembered& remembered) const {
        for (Lifetime lifetime : s_Lifetimes) {
            const StorageHome home = { Reach::ThisScene, lifetime };
            const StoredEntities& stored = GetStored(home);
            auto changes = stored.Changed.find(remembered.Key);
            if (changes != stored.Changed.end() && (home == remembered.BuiltHome || IsMarked(changes->second, Str::HasNewHome)))
                return home;
        }

        return std::nullopt;
    }

    // One that came along doesn't have to be here, unless it was told to wait here
    bool RememberedEntities::IsGone(const Remembered& remembered, const std::set<std::string>& keysOfEveryScene) const {
        const std::string& key = remembered.Key;
        bool isRemoved = std::any_of(std::begin(s_Lifetimes), std::end(s_Lifetimes), [&](Lifetime lifetime) { return GetStored({ Reach::ThisScene, lifetime }).Removed.count(key) > 0; });
        if (isRemoved || keysOfEveryScene.count(key) == 0)
            return isRemoved;

        return FindHomeOfChanges(remembered).value_or(remembered.BuiltHome) == remembered.BuiltHome;
    }

    // What the scene builds can link to it, such as a camera. With the same handle, that link leads to the one that comes back
    void RememberedEntities::KeepHandleFree(Remembered& removed) {
        entt::entity handle = std::exchange(removed.Entity, Entity());
        m_Seen.erase(handle);
        m_Remembered.erase(handle);
        m_BuiltByKey.erase(removed.Key);

        m_FreeHandles[removed.Key] = m_Scene.m_Registry.create(handle);
    }

    Entity RememberedEntities::CreateReturned(const YAML::Node& saved) {
        auto handle = m_FreeHandles.extract(FindSavedKey(saved));
        return handle ? m_Scene.CreateEntityAt(handle.mapped(), "") : m_Scene.CreateEntity();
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

    void RememberedEntities::RemoveGone() {
        std::vector<Remembered*> built;
        for (size_t i = m_FirstNew; i < m_Entities.size(); i++) {
            if (!m_Entities[i].IsAdded && m_Entities[i].Entity.IsValid())
                built.push_back(&m_Entities[i]);
        }

        if (built.empty())
            return;

        const std::set<std::string> keysOfEveryScene = FindKeysOfEveryScene();
        for (Remembered* remembered : built) {
            if (!IsGone(*remembered, keysOfEveryScene))
                continue;

            remembered->WasRemovedOnReturn = true;
            m_UsedKeys.Remove(remembered->Key);
            m_Scene.RemoveEntity(remembered->Entity);
            if (m_ReturningKeys.count(remembered->Key) > 0)
                KeepHandleFree(*remembered);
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

    // What was removed goes first, so the names of what comes back are free. Those that come along are next, so they keep their names
    std::vector<Entity> RememberedEntities::RestoreEntities() {
        YAML::Node entities;
        for (Reach reach : { Reach::EveryScene, Reach::ThisScene }) {
            for (Lifetime lifetime : s_Lifetimes) {
                for (const YAML::Node& entity : GetStored({ reach, lifetime }).Added) {
                    entities.push_back(entity);
                    AddNames(entity, m_ReturningKeys);
                }
            }
        }

        GiveLastingIDs();
        FindNew();
        TakeOutMoved();
        RemoveGone();
        m_ReturningKeys.clear();

        auto create = [this](const YAML::Node& saved) { return CreateReturned(saved); };
        std::vector<Entity> arrived;
        for (Entity returned : SceneSerializer::AddEntities(m_Scene, entities, create)) {
            m_ReturnedEntities.insert(returned);
            bool isArrival = !returned.GetParent() && IsOfEveryScene(returned);
            if (isArrival)
                arrived.push_back(returned);
            if (isArrival || (returned.GetParent() && m_CameAlong.count(returned.GetParent()) > 0))
                m_CameAlong.insert(returned);
        }

        for (const auto& [key, unused] : std::exchange(m_FreeHandles, {}))
            m_Scene.m_Registry.destroy(unused);

        GiveBackToNew();

        std::copy_if(entities.begin(), entities.end(), std::back_inserter(m_WaitForParents), [](const YAML::Node& saved) { return (bool)saved[Str::Parent]; });
        PutBackIntoParents();

        return arrived;
    }

    void RememberedEntities::EndBuilding() {
        GiveLastingIDs();
        GiveBackToNew();
        PutBackIntoParents();

        m_IsBuilding = false;
        m_Scene.m_Registry.each([this](entt::entity entity) {
            BuiltEntity& built = m_BuiltEntities.try_emplace(entity, BuiltEntity { Entity(entity, &m_Scene).GetParent() }).first->second;
            m_Scene.m_Registry.visit(entity, [&](entt::id_type id) { built.Components.insert(id); });
        });
    }

    // All of them are looked at before one is changed, because they can link to each other
    void RememberedEntities::GiveBackToNew() {
        FindNew();
        TakeOutMoved();
        RemoveGone();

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
            remembered->BuiltValues = m_IsBuilding ? remembered->Entity.GetComponent<PersistentComponent>().GetValues().Save() : Variables().Save();
        }

        for (Remembered* remembered : built) {
            std::optional<StorageHome> home = FindHomeOfChanges(*remembered);
            if (!home)
                continue;

            remembered->Home = *home;
            if (m_IsBuilding) {
                remembered->Entity.GetComponent<PersistentComponent>().Reach = home->Reach;
                remembered->Entity.GetComponent<PersistentComponent>().Lifetime = home->Lifetime;
            }

            GiveBack(*remembered, GetStored(*home).Changed.at(remembered->Key));
        }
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

    // Its new parent isn't kept, so one that was moved comes back without a parent, where it stood in the world
    YAML::Node RememberedEntities::FindChanges(const Remembered& remembered) const {
        ComponentData components = SaveComponents(remembered.Entity);
        const bool isTakenOut = WasMovedFromItsParent(remembered.Entity);

        YAML::Node changes(YAML::NodeType::Map);
        if (isTakenOut)
            changes[Str::TakenOut] = true;
        if (isTakenOut && components.count(Str::Transform) > 0)
            SavePlace(remembered.Entity.GetWorldTransform(), components[Str::Transform]);

        for (const auto& [name, data] : components) {
            auto built = remembered.Built.find(name);
            if (built == remembered.Built.end() || (isTakenOut && name == Str::Transform))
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

    void RememberedEntities::StoreRemoved(const std::string& key, const StorageHome& home) const {
        if (!WasReset(home))
            GetStored(home).Removed.insert(key);
    }

    void RememberedEntities::ForgetChanges(const std::string& key) const {
        for (Lifetime lifetime : s_Lifetimes) {
            if (!WasReset({ Reach::ThisScene, lifetime }))
                GetStored({ Reach::ThisScene, lifetime }).Changed.erase(key);
        }
    }

    // Every scene can build one that came along, so all of them have to know when it doesn't any more
    void RememberedEntities::StoreEntity(const Remembered& remembered) const {
        if (remembered.WasRemovedOnReturn)
            return;

        Entity entity = remembered.Entity;
        const bool isThere = entity.IsValid(), isRemembered = isThere && IsRemembered(entity);
        const StorageHome home = isRemembered ? FindHome(entity) : remembered.Home;
        if (WasReset(home))
            return;

        if (!remembered.IsAdded)
            ForgetChanges(remembered.Key);
        if (isThere && !isRemembered)
            return;

        const bool isWhole = isRemembered && IsStoredWhole(remembered);
        if (isWhole && !IsStoredInParent(entity))
            GetStored(home).Added.push_back(SaveWhole(entity));
        if (isWhole && home.Reach == Reach::EveryScene)
            return;

        const bool cameAlong = remembered.BuiltHome.Reach == Reach::EveryScene || m_CameAlong.count(entity) > 0;
        if (cameAlong)
            StoreRemoved(remembered.Key, { Reach::EveryScene, home.Lifetime });
        if (!remembered.IsAdded && (isWhole || !isThere))
            StoreRemoved(remembered.Key, { Reach::ThisScene, home.Lifetime });
        if (!isRemembered || isWhole)
            return;

        YAML::Node changes = FindChanges(remembered);
        if (home != remembered.BuiltHome)
            changes[Str::HasNewHome] = true;
        if (changes.size() > 0)
            GetStored(home).Changed[remembered.Key] = changes;
    }

    void RememberedEntities::Store() {
        GiveBackToNew();

        for (const auto& [home, resetCount] : m_ResetCounts) {
            if (!WasReset(home))
                GetStored(home).Added.clear();
        }

        for (const Remembered& remembered : m_Entities) {
            if (IsRemembered(remembered.Entity) && IsStoredWhole(remembered))
                remembered.Entity.GetComponent<PersistentComponent>().Name = remembered.Key;
        }

        for (const Remembered& remembered : m_Entities)
            StoreEntity(remembered);
    }
}
