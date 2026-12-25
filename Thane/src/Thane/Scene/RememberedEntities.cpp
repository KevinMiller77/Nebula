#include "RememberedEntities.h"

#include <algorithm>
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

    Str( TakenOut          );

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

    static bool IsMarked(const YAML::Node& changes, const char* mark) {
        return changes.IsMap() && changes[mark].as<bool>(false);
    }

    RememberedEntities::RememberedEntities(Scene& scene, const std::string& sceneName)
        : m_Scene(scene), m_SceneName(sceneName) {
        for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile })
            m_ResetCounts[lifetime] = Storage::GetForScene(sceneName, lifetime).m_ResetCount;

        scene.m_Registry.on_construct<PersistentComponent>().connect<&RememberedEntities::OnAdded>(*this);
    }

    RememberedEntities::~RememberedEntities() {
        m_Scene.m_Registry.on_construct<PersistentComponent>().disconnect<&RememberedEntities::OnAdded>(*this);
    }

    StoredEntities& RememberedEntities::GetStored(Lifetime lifetime) const {
        return *Storage::GetForScene(m_SceneName, lifetime).m_Entities;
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
        const Lifetime lifetime = entity.GetComponent<PersistentComponent>().Lifetime;
        Entity child = entity;
        for (Entity parent = entity.GetParent(); parent; parent = parent.GetParent()) {
            if (!IsRemembered(child) && WasMovedFromItsParent(child))
                return false;

            child = parent;
            if (!IsRemembered(parent))
                continue;

            if (parent.GetComponent<PersistentComponent>().Lifetime != lifetime)
                return false;
            if (WasMadeWhilePlaying(parent))
                return true;
        }

        return false;
    }

    std::string RememberedEntities::FindKey(Entity entity, bool isAdded) const {
        const std::string& name = entity.GetComponent<PersistentComponent>().Name;
        if (!name.empty())
            return name;

        const auto& identity = entity.GetComponent<IdentityComponent>();
        if (identity.HasSavedID && !isAdded)
            return identity.ID.ToString();

        return entity.HasDefaultName() ? "" : entity.GetName();
    }

    void RememberedEntities::Remember(Entity entity, const std::string& wantedKey, bool isAdded) {
        auto& persistent = entity.GetComponent<PersistentComponent>();
        std::string key = isAdded ? m_UsedKeys.FindFree(wantedKey, "") : wantedKey;
        auto& identity = entity.GetComponent<IdentityComponent>();
        if (isAdded || !identity.HasSavedID)
            persistent.Name = key;

        if (!isAdded)
            m_BuiltByKey[key] = entity;
        if (!isAdded && !identity.HasSavedID)
            identity.ID = GUID::FromName(m_SceneName, key);

        m_UsedKeys.Add(key);
        m_Remembered.insert(entity);
        m_Entities.push_back({ .Entity = entity, .Key = key, .IsAdded = isAdded, .Lifetime = persistent.Lifetime });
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

            const StoredEntities& stored = GetStored(remembered.Lifetime);
            auto changes = stored.Changed.find(remembered.Key);
            if (changes != stored.Changed.end() && IsMarked(changes->second, Str::TakenOut))
                TakeOutOfParent(remembered.Entity);
        }
    }

    void RememberedEntities::RemoveGone() {
        for (size_t i = m_FirstNew; i < m_Entities.size(); i++) {
            const Remembered& remembered = m_Entities[i];
            if (remembered.IsAdded || GetStored(remembered.Lifetime).Removed.count(remembered.Key) == 0)
                continue;

            m_UsedKeys.Remove(remembered.Key);
            m_Scene.RemoveEntity(remembered.Entity);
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

    // What was removed goes first, so the names of what comes back are free
    void RememberedEntities::RestoreEntities() {
        FindNew();
        TakeOutMoved();
        RemoveGone();

        for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile }) {
            YAML::Node entities;
            for (const YAML::Node& entity : GetStored(lifetime).Added)
                entities.push_back(entity);

            for (Entity returned : SceneSerializer::AddEntities(m_Scene, entities))
                m_ReturnedEntities.insert(returned);
        }

        GiveBackToNew();
    }

    void RememberedEntities::EndBuilding() {
        GiveBackToNew();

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
            const StoredEntities& stored = GetStored(remembered->Lifetime);
            auto changes = stored.Changed.find(remembered->Key);
            if (changes != stored.Changed.end())
                GiveBack(*remembered, changes->second);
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

    // It comes back without a parent, where it stood in the world
    YAML::Node RememberedEntities::SaveWhole(Entity entity) const {
        EntityFilter filter;
        filter.KeepsChild = [this](Entity child) { return IsRemembered(child) ? IsStoredInParent(child) : !WasMovedFromItsParent(child); };
        filter.KeepsComponent = [](Entity part, const ComponentType& type) {
            return IsOutsideKeepAndForget(type) || !part.HasComponent<PersistentComponent>() || part.GetComponent<PersistentComponent>().Keeps(type.Name);
        };

        YAML::Node saved = SceneSerializer::SaveEntity(entity, &filter);
        if (YAML::Node transform = saved[Str::Components][Str::Transform])
            SavePlace(entity.GetWorldTransform(), transform);

        return saved;
    }

    void RememberedEntities::Store() {
        GiveBackToNew();

        for (const auto& [lifetime, resetCount] : m_ResetCounts) {
            if (Storage::GetForScene(m_SceneName, lifetime).m_ResetCount == resetCount)
                GetStored(lifetime).Added.clear();
        }

        for (const Remembered& remembered : m_Entities) {
            if (IsRemembered(remembered.Entity) && IsStoredInParent(remembered.Entity))
                remembered.Entity.GetComponent<PersistentComponent>().Name = remembered.Key;
        }

        for (const Remembered& remembered : m_Entities) {
            if (Storage::GetForScene(m_SceneName, remembered.Lifetime).m_ResetCount != m_ResetCounts[remembered.Lifetime])
                continue;

            StoredEntities& stored = GetStored(remembered.Lifetime);
            if (remembered.IsAdded) {
                if (remembered.Entity.HasComponent<PersistentComponent>() && !IsStoredInParent(remembered.Entity))
                    stored.Added.push_back(SaveWhole(remembered.Entity));
                continue;
            }

            stored.Changed.erase(remembered.Key);
            stored.Removed.erase(remembered.Key);

            if (!remembered.Entity.IsValid()) {
                stored.Removed.insert(remembered.Key);
                continue;
            }

            if (!remembered.Entity.HasComponent<PersistentComponent>())
                continue;

            if (IsStoredInParent(remembered.Entity)) {
                stored.Removed.insert(remembered.Key);
                continue;
            }

            YAML::Node changes = FindChanges(remembered);
            if (changes.size() > 0)
                stored.Changed[remembered.Key] = changes;
        }
    }
}
