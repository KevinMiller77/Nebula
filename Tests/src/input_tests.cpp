#include <doctest/doctest.h>

#include <map>

#include <Core/Input.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>

#ifdef THN_PLATFORM_WINDOWS
#include <Platform/OS/Windows/WindowsInput.h>
#endif

using namespace Thane;

namespace {
    void PressKey(KeyCode key, int repeats = 0, bool taken = false) {
        KeyPressedEvent event((int)key, repeats);
        if (taken)
            event.Handle();

        Input::Update(event);
    }

    void ReleaseKey(KeyCode key) {
        KeyReleasedEvent event((int)key);
        Input::Update(event);
    }
}

TEST_SUITE("Input") {
    TEST_CASE("A key is held from its press until its release") {
        Input::Init();

        PressKey(KeyCode::W);
        PressKey(KeyCode::W, 1);
        CHECK(Input::IsKeyPressed(KeyCode::W));
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::S));

        ReleaseKey(KeyCode::W);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::W));
    }

    TEST_CASE("A press that a layer took isn't held, nor are its repeats") {
        Input::Init();

        PressKey(KeyCode::W, 0, true);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::W));

        PressKey(KeyCode::W, 1);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::W));

        MouseButtonPressedEvent click(MouseCode::ButtonLeft);
        click.Handle();
        Input::Update(click);
        CHECK_FALSE(Input::IsMouseButtonPressed(MouseCode::ButtonLeft));
    }

    TEST_CASE("A release always counts, also when a layer took it") {
        Input::Init();

        MouseButtonPressedEvent pressed(MouseCode::ButtonLeft);
        Input::Update(pressed);
        CHECK(Input::IsMouseButtonPressed(MouseCode::ButtonLeft));

        MouseButtonReleasedEvent released(MouseCode::ButtonLeft);
        released.Handle();
        Input::Update(released);
        CHECK_FALSE(Input::IsMouseButtonPressed(MouseCode::ButtonLeft));
    }

    TEST_CASE("A script's input isn't changed by the real keyboard") {
        Input::Init();
        PressKey(KeyCode::A);

        Input::SetScripted(true);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::A));

        PressKey(KeyCode::W);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::W));

        Input::InjectKey(KeyCode::W, true);
        CHECK(Input::IsKeyPressed(KeyCode::W));

        Input::SetScripted(false);
        CHECK_FALSE(Input::IsKeyPressed(KeyCode::W));
    }

#ifdef THN_PLATFORM_WINDOWS
    TEST_CASE("Windows names keys by place") {
        const auto& keys = WindowsInput::KeyCodeByScanCode;
        CHECK(keys.at(0x11) == KeyCode::W);
        CHECK(keys.at(0x1E) == KeyCode::A);
        CHECK(keys.at(0x1F) == KeyCode::S);
        CHECK(keys.at(0x20) == KeyCode::D);

        CHECK(keys.at(0x01C) == KeyCode::Enter);
        CHECK(keys.at(0x11C) == KeyCode::KPEnter);
        CHECK(keys.at(0x048) == KeyCode::KP8);
        CHECK(keys.at(0x148) == KeyCode::Up);

        std::map<KeyCode, int> places;
        for (const auto& [scanCode, key] : keys)
            places[key]++;

        for (int letter = (int)KeyCode::A; letter <= (int)KeyCode::Z; letter++)
            CHECK(places[(KeyCode)letter] == 1);
        for (int digit = (int)KeyCode::D0; digit <= (int)KeyCode::D9; digit++)
            CHECK(places[(KeyCode)digit] == 1);
    }
#endif
}
