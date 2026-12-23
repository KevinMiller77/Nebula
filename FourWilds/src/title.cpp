#include <title.h>

using namespace Thane;

namespace Title {
    void Fade::OnUpdate(float ts) {
        auto& text = GetComponent<TextComponent>();
        if (text.Hidden)
            return;

        m_Time += ts;

        Ref<Window> window = Application::Get()->GetWindow();
        GetComponent<TransformComponent>().Translation = { window->GetWidth() * 0.5f, window->GetHeight() - TopMargin, 0.0f };

        float fadeOutStart = FourWilds::FadeInSeconds + HoldSeconds;
        float alpha = 1.0f - (m_Time - fadeOutStart) / FadeSeconds;
        text.Color.W = std::clamp(alpha, 0.0f, 1.0f);
        text.Hidden = alpha <= 0.0f;
    }
}
