#pragma once

namespace Thane {
    class Scene;

    struct SceneLeaving {
        Thane::Scene& Scene;
    };

    struct SceneEntered {
        Thane::Scene& Scene;
    };
}
