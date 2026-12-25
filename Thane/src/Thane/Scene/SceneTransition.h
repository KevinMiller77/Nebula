#pragma once

#include <Math/Math.h>

namespace Thane {
    class SceneTransition {
    public:
        virtual ~SceneTransition() = default;

        virtual void Draw(float covered, const Vec2f& screenSize) = 0;

        float OutSeconds = 0.25f;
        float InSeconds = 0.25f;

        bool OldSceneRuns = true;
        bool NewSceneRuns = true;
        bool BlocksActions = true;
    };
}
