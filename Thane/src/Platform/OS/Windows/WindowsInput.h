#pragma once

#include <Core/Input.h>
#include <unordered_map>

namespace Thane {

    class WindowsInput : public Input
    {
        public:
            WindowsInput() = default;

            virtual bool IsKeyPressedAsyncInt(KeyCode key) override;
            virtual bool IsMouseButtonPressedAsyncInt(MouseCode key) override;
            virtual Vec2f GetMousePosInt() override;
            virtual void SetMousePosInt(Vec2f newPos) override;

            static const std::unordered_map<int, KeyCode> KeyCodeByScanCode;

            static std::unordered_map<int, MouseCode> MouseCodeMapWinToThane;
            static std::unordered_map<MouseCode, int> MouseCodeMapThaneToWin;
    };
}