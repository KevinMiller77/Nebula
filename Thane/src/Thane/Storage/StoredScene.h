#pragma once

#include <string>

#include <Scene/SceneEntry.h>

namespace YAML {
    class Node;
}

namespace Thane {
    struct StoredScene {
        std::string Name;
        SceneEntry Entry;

        YAML::Node Save() const;
        static StoredScene Load(const YAML::Node& saved);
    };
}
