#include <doctest/doctest.h>

#include <Core/Input.h>
#include <Events/KeyEvent.h>
#include <Events/MouseEvent.h>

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
}
