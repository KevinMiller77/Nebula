#pragma once

#include <vector>

namespace Thane {
    class Entity;
    class Scene;
    struct SceneEntry;

    struct SceneLeaving {
        Thane::Scene& Scene;
    };

    struct SceneEntered {
        Thane::Scene& Scene;
        const SceneEntry& Entry;
        const std::vector<Entity>& Arrived;
    };
}
