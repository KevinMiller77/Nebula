#include "FadeTransition.h"

#include <Graphics/Renderer2D.h>

namespace Thane {
    void FadeTransition::Draw(float covered, const Vec2f& screenSize) {
        Vec3f center = { screenSize.X * 0.5f, screenSize.Y * 0.5f, 0.0f };
        Vec3f size = { screenSize.X, screenSize.Y, 1.0f };
        Vec4f color = { Color.X, Color.Y, Color.Z, Color.W * covered };

        Renderer2D::DrawQuad(center, size, Vec3f(), color);
    }
}
