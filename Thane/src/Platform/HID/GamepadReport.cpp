#include "GamepadReport.h"

namespace Thane {
    static void LetGo(GamepadTracker::Amounts& amounts) {
        for (auto& [input, amount] : amounts)
            amount = Vec2f(0.0f, 0.0f);
    }

    void GamepadReport::ReadButtons(const uint8* bytes, const std::vector<ReportButton>& buttons) {
        for (const ReportButton& button : buttons)
            Buttons[button.Input] = { (float)((bytes[button.Byte] >> button.Bit) & 1), 0.0f };
    }

    void GamepadReport::LetGoOfEverything() {
        LetGo(Sticks);
        LetGo(Buttons);
    }
}
