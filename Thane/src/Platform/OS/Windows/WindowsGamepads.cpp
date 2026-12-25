#include "WindowsGamepads.h"

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <algorithm>
#include <limits>

#include <Windows.h>
#include <Xinput.h>

namespace Thane {
    static const std::pair<GamepadCode, WORD> s_Buttons[] = {
        { GamepadCode::South, XINPUT_GAMEPAD_A }, { GamepadCode::East, XINPUT_GAMEPAD_B },
        { GamepadCode::West, XINPUT_GAMEPAD_X }, { GamepadCode::North, XINPUT_GAMEPAD_Y },
        { GamepadCode::LeftShoulder, XINPUT_GAMEPAD_LEFT_SHOULDER }, { GamepadCode::RightShoulder, XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { GamepadCode::Start, XINPUT_GAMEPAD_START }, { GamepadCode::Select, XINPUT_GAMEPAD_BACK },
        { GamepadCode::LeftStickPress, XINPUT_GAMEPAD_LEFT_THUMB }, { GamepadCode::RightStickPress, XINPUT_GAMEPAD_RIGHT_THUMB }
    };

    static Vec2f ReadStick(SHORT x, SHORT y) {
        auto scaleAxis = [](SHORT value) { return std::max(value / (float)std::numeric_limits<SHORT>::max(), -1.0f); };
        return { scaleAxis(x), scaleAxis(y) };
    }

    static Vec2f ReadTrigger(BYTE value) {
        return { value / (float)std::numeric_limits<BYTE>::max(), 0.0f };
    }

    static float ReadButton(WORD pressed, WORD button) {
        return pressed & button ? 1.0f : 0.0f;
    }

    static Vec2f ReadDirectionPad(WORD pressed) {
        return { ReadButton(pressed, XINPUT_GAMEPAD_DPAD_RIGHT) - ReadButton(pressed, XINPUT_GAMEPAD_DPAD_LEFT),
                 ReadButton(pressed, XINPUT_GAMEPAD_DPAD_UP) - ReadButton(pressed, XINPUT_GAMEPAD_DPAD_DOWN) };
    }

    static GamepadTracker::Amounts ReadSticks(const XINPUT_GAMEPAD& gamepad) {
        return {
            { GamepadCode::LeftStick, ReadStick(gamepad.sThumbLX, gamepad.sThumbLY) },
            { GamepadCode::RightStick, ReadStick(gamepad.sThumbRX, gamepad.sThumbRY) }
        };
    }

    static GamepadTracker::Amounts ReadButtons(const XINPUT_GAMEPAD& gamepad) {
        GamepadTracker::Amounts amounts = {
            { GamepadCode::DPad, ReadDirectionPad(gamepad.wButtons) },
            { GamepadCode::LeftTrigger, ReadTrigger(gamepad.bLeftTrigger) },
            { GamepadCode::RightTrigger, ReadTrigger(gamepad.bRightTrigger) }
        };

        for (const auto& [input, button] : s_Buttons)
            amounts[input] = { ReadButton(gamepad.wButtons, button), 0.0f };

        return amounts;
    }

    WindowsGamepads::WindowsGamepads() : WindowsGamepads(XInputGetState) {}

    WindowsGamepads::WindowsGamepads(const ReadSlotFn& readSlot) : m_ReadSlot(readSlot) {}

    void WindowsGamepads::SendInputs(const GamepadTracker::EventCallbackFn& send) {
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; slot++) {
            XINPUT_STATE state = {};
            if (m_ReadSlot(slot, &state) != ERROR_SUCCESS) {
                m_Tracker.SendLost((int)slot, send);
                continue;
            }

            m_Tracker.SendIfNew((int)slot, GamepadKind::Xbox, send);
            m_Tracker.SendChanges((int)slot, ReadSticks(state.Gamepad), send);
            m_Tracker.SendChanges((int)slot, ReadButtons(state.Gamepad), send);
        }
    }
}

#endif
