#include "StorageSnapshot.h"

#include <algorithm>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Storage/FieldsYAML.h>
#include <Storage/StoredScene.h>
#include <Utils/Logging.h>
#include <Utils/TextYAML.h>

namespace Thane {
    Str( Storage );
    Str( Scenes  );
    Str( Entry   );

    StorageSnapshot::StorageSnapshot(Lifetime lifetime, const YAML::Node& data) : m_Lifetime(lifetime), m_Data(CreateRef<const YAML::Node>(YAML::Clone(data))) {}

    StorageSnapshot StorageSnapshot::MakeEmpty(Lifetime lifetime) {
        return StorageSnapshot(lifetime, YAML::Node(YAML::NodeType::Map));
    }

    YAML::Node StorageSnapshot::Save() const {
        YAML::Node saved = YAML::Clone(*m_Data);
        saved[Str::Storage] = SaveValue(m_Lifetime);

        return saved;
    }

    std::optional<StoredScene> StorageSnapshot::GetScene() const {
        const YAML::Node entry = (*m_Data)[Str::Entry];
        return IsMissing(entry) ? std::nullopt : std::optional(StoredScene::Load(entry));
    }

    static bool IsMapOrMissing(const YAML::Node& saved) {
        return IsMissing(saved) || saved.IsMap();
    }

    static bool HasReadableScenes(const YAML::Node& scenes) {
        if (IsMissing(scenes) || !scenes.IsMap())
            return IsMissing(scenes);

        return std::all_of(scenes.begin(), scenes.end(), [](const auto& scene) { return scene.first.IsScalar() && Storage::IsReadable(scene.second); });
    }

    std::optional<StorageSnapshot> StorageSnapshot::Load(const YAML::Node& saved) {
        Lifetime lifetime = Lifetime::Playthrough;
        bool isReadable = Storage::IsReadable(saved) && HasReadableScenes(saved[Str::Scenes]) && IsMapOrMissing(saved[Str::Entry]);
        if (isReadable && !IsMissing(saved[Str::Storage]) && saved[Str::Storage].IsScalar() && LoadItem(saved[Str::Storage], lifetime))
            return StorageSnapshot(lifetime, saved);

        LOG_ERR("[Storage] The saved snapshot is broken, so it isn't loaded\n");

        return std::nullopt;
    }
}
