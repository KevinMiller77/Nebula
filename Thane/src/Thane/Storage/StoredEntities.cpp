#include "StoredEntities.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Scene/SceneSerializer.h>
#include <Utils/GUID.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Changed );
    Str( Removed );
    Str( Added   );

    Str( Id       );
    Str( Children );

    static bool ContainsID(const YAML::Node& entity, const std::string& id) {
        const YAML::Node children = entity[Str::Children];
        return ReadText(entity[Str::Id]) == id || std::any_of(children.begin(), children.end(), [&](const YAML::Node& child) { return ContainsID(child, id); });
    }

    // Also inside another one
    bool StoredEntities::HasAdded(const std::string& id) const {
        return std::any_of(Added.begin(), Added.end(), [&](const YAML::Node& entity) { return ContainsID(entity, id); });
    }

    void StoredEntities::Save(YAML::Node& data) const {
        for (const auto& [name, changes] : Changed)
            data[Str::Changed][name] = YAML::Clone(changes);

        for (const std::string& id : Removed)
            data[Str::Removed].push_back(id);

        for (const YAML::Node& entity : Added)
            data[Str::Added].push_back(YAML::Clone(entity));
    }

    static bool HasReadableKeys(const YAML::Node& changed, const YAML::Node& removed) {
        return std::none_of(changed.begin(), changed.end(), [](const auto& entity) { return ReadText(entity.first).empty(); }) &&
               std::none_of(removed.begin(), removed.end(), [](const YAML::Node& id) { return !GUID::FromString(ReadText(id)).IsValid(); });
    }

    bool StoredEntities::IsReadable(const YAML::Node& data) {
        try {
            SceneSerializer::ThrowIfEntitiesBroken(data[Str::Added]);
        } catch (const YAML::Exception&) {
            return false;
        }

        const YAML::Node changed = data[Str::Changed], removed = data[Str::Removed];
        return (IsMissing(changed) || changed.IsMap()) && (IsMissing(removed) || removed.IsSequence()) && HasReadableKeys(changed, removed);
    }

    StoredEntities StoredEntities::Load(const YAML::Node& data) {
        StoredEntities entities;
        for (const auto& changed : data[Str::Changed])
            entities.Changed[changed.first.Scalar()] = YAML::Clone(changed.second);

        for (const YAML::Node& id : data[Str::Removed])
            entities.Removed.insert(ReadText(id));

        for (const YAML::Node& entity : data[Str::Added])
            entities.Added.push_back(YAML::Clone(entity));

        return entities;
    }
}
