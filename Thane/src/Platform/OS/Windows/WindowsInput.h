#pragma once

#include <Core/Input.h>
#include <unordered_map>

namespace Thane {

    // Map to convert all thane KeyCodes to Windows virtual key codes

    class WindowsInput : public Input
    {
        public:
            WindowsInput() = default;

            virtual bool IsKeyPressedAsyncInt(KeyCode key) override;
            virtual bool IsMouseButtonPressedAsyncInt(MouseCode key) override;
            virtual Vec2f GetMousePosInt() override;
            virtual void SetMousePosInt(Vec2f newPos) override;

            static std::unordered_map<int, KeyCode> KeyCodeMapWinToThane;
            static std::unordered_map<KeyCode, int> KeyCodeMapThaneToWin;

            static std::unordered_map<int, MouseCode> MouseCodeMapWinToThane;
            static std::unordered_map<MouseCode, int> MouseCodeMapThaneToWin;
    };
}