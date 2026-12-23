#include <art.h>
#include <title.h>

using namespace Thane;

namespace Title {
    void Fade::OnUpdate(float ts) {
        auto& text = GetComponent<TextComponent>();
        if (text.Hidden)
            return;

        m_Time += ts;

        Ref<Window> window = Application::Get()->GetWindow();
        GetComponent<TransformComponent>().Translation = { window->GetWidth() * 0.5f, window->GetHeight() - ETitle::TopMargin, 0.0f };

        float fadeOutStart = FourWilds::FadeInSeconds + ETitle::HoldSeconds;
        float alpha = 1.0f - (m_Time - fadeOutStart) / ETitle::FadeSeconds;
        text.Color.W = std::clamp(alpha, 0.0f, 1.0f);
        text.Hidden = alpha <= 0.0f;
    }

    ETitle::ETitle(Thane::Entity entity) : Entity(entity) {
        GetComponent<RootEntityComponent>().ScreenOverlay = true;

        auto& text = AddComponent<TextComponent>(FourWilds::GameName, 64.0f);
        text.Font = Art::TitleFont.Load()->GetFont();
        text.Align = TextAlign::Center;

        AddComponent<NativeScriptComponent>().Bind<Fade>();
    }
}
