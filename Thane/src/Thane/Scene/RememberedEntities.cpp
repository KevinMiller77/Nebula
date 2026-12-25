#include "RememberedEntities.h"

#include <utility>

#include <Core/ThaneCommon.h>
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

    // A script is made again and starts fresh, so it isn't kept
    static bool IsKept(const ComponentType& type, Entity entity) {
        bool isOwn = type.ID == entt::type_info<PersistentComponent>::id() || type.ID == entt::type_info<NativeScriptComponent>::id();
        return !isOwn && type.Has(entity) && entity.GetComponent<PersistentComponent>().Keeps(type.Name);
    }

    RememberedEntities::RememberedEntities(Scene& scene, const std::string& sceneName, bool hasFixedIDs)
        : m_Scene(scene), m_SceneName(sceneName), m_HasFixedIDs(hasFixedIDs) {
        for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile })
            m_ResetCounts[lifetime] = Storage::GetForScene(sceneName, lifetime).m_ResetCount;

        scene.m_Registry.on_construct<PersistentComponent>().connect<&RememberedEntities::OnAdded>(*this);
    }

    StoredEntities& RememberedEntities::GetStored(Lifetime lifetime) const {
        return *Storage::GetForScene(m_SceneName, lifetime).m_Entities;
    }

    std::string RememberedEntities::FindKey(Entity entity) const {
        const std::string& name = entity.GetComponent<PersistentComponent>().Name;
        if (!name.empty())
            return name;

        if (m_HasFixedIDs)
            return entity.GetComponent<IdentityComponent>().ID.ToString();

        return entity.HasDefaultName() ? "" : entity.GetName();
    }

    std::vector<RememberedEntities::Remembered> RememberedEntities::FindNew() {
        auto view = m_Scene.GetView<PersistentComponent>();

        std::vector<Remembered> added;
        for (auto handle = view.rbegin(); handle != view.rend(); ++handle) {
            if (!m_Seen.insert(*handle).second)
                continue;

            Entity entity(*handle, &m_Scene);
            std::string key = FindKey(entity);
            if (key.empty()) {
                LOG_ERR("[Storage] %s in %s needs a name, so it isn't kept\n", entity.GetName().c_str(), m_SceneName.c_str());
                continue;
            }

            Entity& same = m_BuiltByKey[key];
            if (same.IsValid()) {
                LOG_ERR("[Storage] %s and %s in %s are both kept as %s, so the second one isn't kept\n", same.GetName().c_str(), entity.GetName().c_str(), m_SceneName.c_str(), key.c_str());
                continue;
            }

            if (!m_HasFixedIDs)
                entity.GetComponent<PersistentComponent>().Name = key;

            same = entity;
            added.push_back({ entity, key, entity.GetComponent<PersistentComponent>().Lifetime });
        }

        return added;
    }

    RememberedEntities::ComponentData RememberedEntities::SaveComponents(Entity entity) {
        ComponentData components;
        for (const ComponentType& type : ComponentTypes::GetAll()) {
            if (!IsKept(type, entity))
                continue;

            YAML::Node data;
            if (type.Save)
                type.Save(entity, data);
            components[type.Name] = YAML::Clone(data);
        }

        return components;
    }

    // All of them are looked at before one is changed, because they can link to each other
    void RememberedEntities::GiveBackToNew() {
        if (!std::exchange(m_HasNew, false))
            return;

        std::vector<Remembered> added = FindNew();
        for (Remembered& remembered : added) {
            if (!m_HasFixedIDs)
                remembered.Entity.GetComponent<IdentityComponent>().ID = GUID::FromName(m_SceneName, remembered.Key);
        }

        for (Remembered& remembered : added) {
            const auto& persistent = remembered.Entity.GetComponent<PersistentComponent>();
            if (persistent.KeepsUnlisted())
                SceneSerializer::WarnAboutUnregistered(remembered.Entity, &persistent);

            remembered.Built = SaveComponents(remembered.Entity);
            remembered.BuiltValues = remembered.Entity.GetComponent<PersistentComponent>().GetValues().Save();
        }

        for (Remembered& remembered : added) {
            if (GetStored(remembered.Lifetime).Removed.count(remembered.Key) > 0)
                m_Scene.RemoveEntity(remembered.Entity);
        }

        for (Remembered& remembered : added) {
            if (!remembered.Entity.IsValid())
                continue;

            const StoredEntities& stored = GetStored(remembered.Lifetime);
            auto changes = stored.Changed.find(remembered.Key);
            if (changes != stored.Changed.end())
                GiveBack(remembered, changes->second);
        }

        m_Entities.insert(m_Entities.end(), added.begin(), added.end());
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
        if (HasMissingField(changes))
            type->Reset(entity);

        type->Add(entity);
        if (!type->Load)
            return;

        try {
            type->Load(entity, wasBuilt ? ApplyChangedFields(built->second, changes) : changes);
        } catch (const YAML::Exception& error) {
            LOG_ERR("[Storage] The component %s of %s is broken, so it is as built: %s\n", name.c_str(), remembered.Key.c_str(), error.what());
            if (wasBuilt)
                type->Load(entity, built->second);
            else
                type->Remove(entity);
        }
    }

    YAML::Node RememberedEntities::FindChanges(const Remembered& remembered) {
        YAML::Node changes(YAML::NodeType::Map);
        for (const auto& [name, data] : SaveComponents(remembered.Entity)) {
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

        for (const auto& [name, data] : remembered.Built) {
            if (!ComponentTypes::Find(name)->Has(remembered.Entity))
                changes[Str::RemovedComponents].push_back(name);
        }

        YAML::Node values = remembered.Entity.GetComponent<PersistentComponent>().GetValues().Save();
        if (FindChangedFields(remembered.BuiltValues, values))
            changes[Str::Values] = values;

        return changes;
    }

    void RememberedEntities::Store() {
        GiveBackToNew();

        for (const Remembered& remembered : m_Entities) {
            if (Storage::GetForScene(m_SceneName, remembered.Lifetime).m_ResetCount != m_ResetCounts[remembered.Lifetime])
                continue;

            StoredEntities& stored = GetStored(remembered.Lifetime);
            stored.Changed.erase(remembered.Key);
            stored.Removed.erase(remembered.Key);

            if (!remembered.Entity.IsValid()) {
                stored.Removed.insert(remembered.Key);
                continue;
            }

            if (!remembered.Entity.HasComponent<PersistentComponent>())
                continue;

            YAML::Node changes = FindChanges(remembered);
            if (changes.size() > 0)
                stored.Changed[remembered.Key] = changes;
        }
    }
}
