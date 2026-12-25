#include "StoredEntities.h"

#include <algorithm>

#include <Core/ThaneCommon.h>
#include <Scene/SceneSerializer.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Changed );
    Str( Removed );
    Str( Added   );

    void StoredEntities::Save(YAML::Node& data) const {
        for (const auto& [name, changes] : Changed)
            data[Str::Changed][name] = YAML::Clone(changes);

        for (const std::string& name : Removed)
            data[Str::Removed].push_back(name);

        for (const YAML::Node& entity : Added)
            data[Str::Added].push_back(YAML::Clone(entity));
    }

    static bool HasReadableNames(const YAML::Node& changed, const YAML::Node& removed) {
        return std::none_of(changed.begin(), changed.end(), [](const auto& entity) { return ReadText(entity.first).empty(); }) &&
               std::none_of(removed.begin(), removed.end(), [](const YAML::Node& name) { return ReadText(name).empty(); });
    }

    bool StoredEntities::IsReadable(const YAML::Node& data) {
        try {
            SceneSerializer::ThrowIfEntitiesBroken(data[Str::Added]);
        } catch (const YAML::Exception&) {
            return false;
        }

        const YAML::Node changed = data[Str::Changed], removed = data[Str::Removed];
        return (IsMissing(changed) || changed.IsMap()) && (IsMissing(removed) || removed.IsSequence()) && HasReadableNames(changed, removed);
    }

    StoredEntities StoredEntities::Load(const YAML::Node& data) {
        StoredEntities entities;
        for (const auto& changed : data[Str::Changed])
            entities.Changed[changed.first.Scalar()] = YAML::Clone(changed.second);

        for (const YAML::Node& name : data[Str::Removed])
            entities.Removed.insert(ReadText(name));

        for (const YAML::Node& entity : data[Str::Added])
            entities.Added.push_back(YAML::Clone(entity));

        return entities;
    }
}
