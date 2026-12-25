#include <doctest/doctest.h>

#include <InputTest/InputWatcher.h>

#include "played_input.h"

using namespace Thane;

namespace {
    struct Watching {
        InputWatcher Watcher;
        PlayedInput Played { [this](Event& event) { Watcher.OnEvent(event); }, [this](float ts) { Watcher.AddTime(ts); } };

        void ListenTo(const std::string& name, const ActionInput& input) {
            Ref<ActionSet> set = CreateRef<ActionSet>();
            set->Add({ name, { input } });
            Actions::Push(set);
            Played.Wait(0.03f);
        }
    };
}

TEST_SUITE("InputWatcher") {
    TEST_CASE("A press is heard from the device and from its action") {
        Watching watching;
        watching.ListenTo("Key.Q", KeyCode::Q);
        watching.Played.PressKey(KeyCode::Q);

        CHECK(watching.Watcher.GetInput(KeyCode::Q).Presses == 1);
        CHECK_FALSE(watching.Watcher.GetInput(KeyCode::Q).IsPressed);
        CHECK(watching.Watcher.GetAction("Key.Q").Moments == std::vector<ActionMoment> { ActionMoment::Started, ActionMoment::Triggered, ActionMoment::Stopped });
        CHECK(watching.Watcher.GetAction("Key.Q").OngoingCount > 0);
    }

    TEST_CASE("Forgetting keeps what is still held") {
        Watching watching;
        watching.ListenTo("Key.W", KeyCode::W);
        watching.Played.PressKey(KeyCode::Q);
        watching.Played.HoldKey(KeyCode::W);
        watching.Watcher.Forget();

        CHECK_FALSE(watching.Watcher.GetInput(KeyCode::Q).WasPressed());
        CHECK(watching.Watcher.GetInput(KeyCode::W).WasPressed());
        CHECK(watching.Watcher.GetInput(KeyCode::W).Presses == 0);
        CHECK(watching.Watcher.GetAction("Key.W").Moments.size() == 2);
    }

    TEST_CASE("A key that shakes shows a very short pause") {
        Watching watching;
        watching.Played.PressKey(KeyCode::Q);
        watching.Played.Send(KeyPressedEvent((int)KeyCode::Q, 0));
        watching.Played.Send(KeyReleasedEvent((int)KeyCode::Q));
        watching.Played.Send(KeyPressedEvent((int)KeyCode::Q, 0));

        CHECK(watching.Watcher.GetInput(KeyCode::Q).Presses == 3);
        CHECK(watching.Watcher.GetInput(KeyCode::Q).ShortestPause == 0.0f);
    }

    TEST_CASE("Only the watched gamepad is heard, and the other one is remembered") {
        Watching watching;
        watching.Played.Send(GamepadFoundEvent(0, GamepadKind::Xbox));
        watching.Played.Send(GamepadFoundEvent(1, GamepadKind::Switch));
        watching.Watcher.Watch({ &ControlSurface::Find(InputCode::DeviceKind::Gamepad, GamepadKind::Xbox), 0 });

        watching.Played.Send(GamepadInputEvent(1, GamepadCode::East, { 1.0f, 0.0f }));
        CHECK_FALSE(watching.Watcher.GetInput(GamepadCode::East).WasPressed());
        CHECK(watching.Watcher.GetOtherGamepads().count(1) == 1);

        std::optional<SurfaceUse> use = watching.Watcher.TakeUse();
        REQUIRE(use);
        CHECK(use->Surface->Kind == GamepadKind::Switch);
        CHECK(use->Gamepad == 1);
        CHECK_FALSE(watching.Watcher.TakeUse());
    }

    TEST_CASE("Moving the mouse isn't using it, but turning the wheel is") {
        Watching watching;
        watching.Played.Send(MouseMovedEvent({ 10.0f, 10.0f }));
        watching.Played.Send(MouseMovedEvent({ 40.0f, 5.0f }));
        CHECK(watching.Watcher.GetMouseTravel() == Vec2f(30.0f, 5.0f));
        CHECK_FALSE(watching.Watcher.TakeUse());

        watching.Played.Send(MouseScrolledEvent(0.0f, -0.2f));
        CHECK(watching.Watcher.GetInput(MouseCode::WheelDown).Presses == 1);
        CHECK(watching.Watcher.TakeUse()->Surface->Device == InputCode::DeviceKind::Mouse);
    }
}
