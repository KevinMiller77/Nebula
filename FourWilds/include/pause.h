#pragma once

#include <action_names.h>
#include <fourwilds_common.h>

namespace Pause {
    class Paused : public Thane::AppState, public Thane::TriggeredListener<Str::Resume> {
    public:
        static constexpr float TextSize = 64.0f;

        Paused();

        void OnDraw(const Thane::Vec2f& screenSize) override;

    protected:
        void OnEvent(const Thane::Triggered<Str::Resume>& action) override;

    private:
        Ref<Thane::FontAsset> m_Font;
    };
}
