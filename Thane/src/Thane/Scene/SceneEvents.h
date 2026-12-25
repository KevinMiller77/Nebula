#pragma once

namespace Thane {
    class Scene;
    struct SceneEntry;

    struct SceneLeaving {
        Thane::Scene& Scene;
    };

    struct SceneEntered {
        Thane::Scene& Scene;
        const SceneEntry& Entry;
    };
}
