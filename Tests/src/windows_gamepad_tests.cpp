#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_WINDOWS

#include <map>

#include <Windows.h>
#include <Xinput.h>

#include <Platform/OS/Windows/WindowsGamepads.h>

#include "sent_inputs.h"

using namespace Thane;

namespace {
    struct FakeGamepads {
        SentInputs Update() {
            SentInputs sent;
            Gamepads.SendInputs(CollectInto(sent, Lost, Found));
            return sent;
        }

        std::map<DWORD, XINPUT_GAMEPAD> PluggedIn;
        DWORD AbsentError = ERROR_DEVICE_NOT_CONNECTED;
        std::vector<int> Lost;
        FoundGamepads Found;

        WindowsGamepads Gamepads = WindowsGamepads([this](DWORD slot, XINPUT_STATE* state) -> DWORD {
            auto found = PluggedIn.find(slot);
            if (found == PluggedIn.end())
                return AbsentError;

            state->Gamepad = found->second;
            return ERROR_SUCCESS;
        });
    };

    const Vec2f Rest = { 0.0f, 0.0f };
    const Vec2f Pressed = { 1.0f, 0.0f };
}

TEST_SUITE("WindowsGamepads") {
    TEST_CASE("Every button of a Windows gamepad has its place") {
        FakeGamepads fakes;
        XINPUT_GAMEPAD& gamepad = fakes.PluggedIn[0];
        CHECK(fakes.Update().empty());

        const std::pair<WORD, SentInput> buttons[] = {
            { XINPUT_GAMEPAD_A, { 0, GamepadCode::South, Pressed } }, { XINPUT_GAMEPAD_B, { 0, GamepadCode::East, Pressed } },
            { XINPUT_GAMEPAD_X, { 0, GamepadCode::West, Pressed } }, { XINPUT_GAMEPAD_Y, { 0, GamepadCode::North, Pressed } },
            { XINPUT_GAMEPAD_START, { 0, GamepadCode::Start, Pressed } }, { XINPUT_GAMEPAD_BACK, { 0, GamepadCode::Select, Pressed } },
            { XINPUT_GAMEPAD_LEFT_SHOULDER, { 0, GamepadCode::LeftShoulder, Pressed } }, { XINPUT_GAMEPAD_RIGHT_SHOULDER, { 0, GamepadCode::RightShoulder, Pressed } },
            { XINPUT_GAMEPAD_LEFT_THUMB, { 0, GamepadCode::LeftStickPress, Pressed } }, { XINPUT_GAMEPAD_RIGHT_THUMB, { 0, GamepadCode::RightStickPress, Pressed } },
            { XINPUT_GAMEPAD_DPAD_UP, { 0, GamepadCode::DPad, { 0.0f, 1.0f } } }, { XINPUT_GAMEPAD_DPAD_DOWN, { 0, GamepadCode::DPad, { 0.0f, -1.0f } } },
            { XINPUT_GAMEPAD_DPAD_LEFT, { 0, GamepadCode::DPad, { -1.0f, 0.0f } } }, { XINPUT_GAMEPAD_DPAD_RIGHT, { 0, GamepadCode::DPad, { 1.0f, 0.0f } } },
            { XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_RIGHT, { 0, GamepadCode::DPad, { 1.0f, 1.0f } } }
        };
        for (const auto& [button, input] : buttons) {
            gamepad.wButtons = button;
            CHECK(fakes.Update() == SentInputs { input });
            gamepad.wButtons = 0;
            CHECK(fakes.Update() == SentInputs { { 0, input.Input, Rest } });
        }
    }

    TEST_CASE("Triggers and sticks reach their ends, and up is positive") {
        FakeGamepads fakes;
        XINPUT_GAMEPAD& gamepad = fakes.PluggedIn[0];

        gamepad.bLeftTrigger = 255;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::LeftTrigger, Pressed } });
        gamepad.bRightTrigger = 51;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::RightTrigger, { 0.2f, 0.0f } } });

        gamepad.sThumbLX = -32768;
        gamepad.sThumbLY = 32767;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::LeftStick, { -1.0f, 1.0f } } });
        gamepad.sThumbRX = 32767;
        gamepad.sThumbRY = -32768;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::RightStick, { 1.0f, -1.0f } } });

        gamepad.sThumbLX = 16384;
        gamepad.sThumbLY = -8192;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::LeftStick, { 16384 / 32767.0f, -8192 / 32767.0f } } });
    }

    TEST_CASE("Sticks are sent before the buttons of the same frame on Windows") {
        FakeGamepads fakes;
        fakes.PluggedIn[0].sThumbRX = 32767;
        fakes.PluggedIn[0].wButtons = XINPUT_GAMEPAD_A;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::RightStick, { 1.0f, 0.0f } }, { 0, GamepadCode::South, Pressed } });
    }

    TEST_CASE("Windows hears four gamepads, each with its own number") {
        FakeGamepads fakes;
        for (DWORD slot = 0; slot < 4; slot++)
            fakes.PluggedIn[slot].wButtons = XINPUT_GAMEPAD_A;

        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed }, { 1, GamepadCode::South, Pressed }, { 2, GamepadCode::South, Pressed }, { 3, GamepadCode::South, Pressed } });
    }

    TEST_CASE("A gamepad that can't be read lets go, whatever the error is") {
        FakeGamepads fakes;
        fakes.AbsentError = ERROR_GEN_FAILURE;
        fakes.PluggedIn[0].wButtons = XINPUT_GAMEPAD_A;
        fakes.Update();

        fakes.PluggedIn.erase(0);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Rest } });
    }

    TEST_CASE("Unplugging lets go of what was held, and the other gamepads keep their numbers") {
        FakeGamepads fakes;
        fakes.PluggedIn[0].wButtons = XINPUT_GAMEPAD_A;
        fakes.PluggedIn[3].wButtons = XINPUT_GAMEPAD_B;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed }, { 3, GamepadCode::East, Pressed } });

        fakes.PluggedIn.erase(0);
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Rest } });
        CHECK(fakes.Update().empty());
        CHECK(fakes.Lost == std::vector<int> { 0 });
        CHECK(fakes.Found == FoundGamepads { { 0, GamepadKind::Xbox }, { 3, GamepadKind::Xbox } });

        fakes.PluggedIn[0].wButtons = XINPUT_GAMEPAD_A;
        CHECK(fakes.Update() == SentInputs { { 0, GamepadCode::South, Pressed } });
    }
}

#endif
