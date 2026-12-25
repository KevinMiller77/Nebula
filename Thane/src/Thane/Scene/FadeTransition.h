#pragma once

#include <Scene/SceneTransition.h>

namespace Thane {
    class FadeTransition : public SceneTransition {
    public:
        void Draw(float covered, const Vec2f& screenSize) override;

        Vec4f Color = { 0.0f, 0.0f, 0.0f, 1.0f };
    };
}
