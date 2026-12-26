#include <pause.h>

using namespace Thane;

Str( Title  );
Str( Paused );

namespace Pause {
    static const Vec4f s_Shade = { 0.0f, 0.0f, 0.0f, 0.5f };

    Paused::Paused() {
        PausesBelow = true;
        ActionSets = { AssetManager::Load<ActionSet>(Str::Pause) };
        m_Font = AssetManager::Load<FontAsset>(Str::Title);
    }

    void Paused::OnDraw(const Vec2f& screenSize) {
        Vec3f center = { screenSize.X * 0.5f, screenSize.Y * 0.5f, 0.0f };
        Renderer2D::DrawQuad(center, { screenSize.X, screenSize.Y, 1.0f }, Vec3f(), s_Shade);

        TextParams text;
        text.Align = TextAlign::Center;
        text.Size = TextSize;

        float middleOfLine = (m_Font->GetFont()->GetAscent() - 0.5f) * TextSize;
        Renderer2D::DrawString(Str::Paused, m_Font->GetFont(), center - Vec3f(0.0f, middleOfLine, 0.0f), text);
    }

    void Paused::OnEvent(const Triggered<Str::Resume>& action) {
        Close();
    }
}
