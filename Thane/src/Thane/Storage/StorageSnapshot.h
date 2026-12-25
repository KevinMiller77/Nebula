#pragma once

#include <optional>

#include <Core/Ref.h>
#include <Storage/Storage.h>

namespace YAML {
    class Node;
}

namespace Thane {
    struct StoredScene;

    class StorageSnapshot {
    public:
        static std::optional<StorageSnapshot> Load(const YAML::Node& saved);
        static StorageSnapshot MakeEmpty(Lifetime lifetime);
        YAML::Node Save() const;

        Lifetime GetLifetime() const { return m_Lifetime; }
        std::optional<StoredScene> GetScene() const;

    private:
        StorageSnapshot(Lifetime lifetime, const YAML::Node& data);

        Lifetime m_Lifetime;
        Ref<const YAML::Node> m_Data;

        friend class Storage;
    };
}
