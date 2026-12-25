#include <doctest/doctest.h>

#include <algorithm>

#include <InputTest/InputTest.h>
#include <Utils/FileIO.h>

#include "played_input.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    struct Testing {
        TempFolder Folder;
        InputTest Test { Folder.Path() };
        PlayedInput Played { [this](Event& event) { Test.OnEvent(event); }, [this](float ts) { Test.Update(ts); } };

        void StartKeyboard() {
            Test.Start({ &ControlSurface::Find(InputCode::DeviceKind::Keyboard) });
            Played.Wait(0.05f);
        }

        void StartGamepad(GamepadKind kind) {
            Played.Send(GamepadFoundEvent(0, kind));
            Played.PressGamepad(GamepadCode::North);
            REQUIRE(Test.GetStep());
            Played.Wait(5.0f);
        }

        void SkipTo(const std::string& title) {
            while (Test.GetStep() && Test.GetStep()->Title.find(title) == std::string::npos)
                Test.Answer(StepOutcome::Missing, "");

            REQUIRE(Test.GetStep());
            Played.Wait(0.05f);
        }

        const StepResult& GetLast() { return Test.GetReport().GetResults().back(); }

        std::string ReadReport() {
            std::string text;
            LoadFile(Test.GetReport().GetFile().u8string(), text);
            return text;
        }
    };
}

TEST_SUITE("InputTest") {
    TEST_CASE("The first device used is tested, and after it the next one") {
        Testing testing;
        testing.Played.PressKey(KeyCode::Space);
        CHECK(testing.Test.GetTested().Surface->Name == "Keyboard");

        testing.Played.Send(MouseButtonPressedEvent(MouseCode::ButtonLeft));
        testing.Played.Send(MouseButtonReleasedEvent(MouseCode::ButtonLeft));
        testing.Played.Wait(0.1f);
        CHECK(testing.Test.GetTested().Surface->Name == "Keyboard");

        testing.Test.Stop();
        testing.Played.PressKey(KeyCode::Space);
        CHECK_FALSE(testing.Test.GetStep());

        testing.Played.Send(GamepadFoundEvent(2, GamepadKind::Switch));
        testing.Played.Wait(0.1f);
        CHECK_FALSE(testing.Test.GetStep());

        testing.Played.MoveGamepad(GamepadCode::East, { 1.0f, 0.0f }, 2);
        CHECK(testing.Test.GetTested().Surface->Name == "Switch gamepad");
        CHECK(testing.Test.GetTested().Gamepad == 2);
    }

    TEST_CASE("A key that works moves on, and a wrong one is written down") {
        Testing testing;
        testing.StartKeyboard();

        InputCode first = testing.Test.GetStep()->Wanted.front();
        testing.Played.PressKey((KeyCode)first.Code);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);

        testing.Played.PressKey(KeyCode::Pause);
        testing.Played.PressKey((KeyCode)testing.Test.GetStep()->Wanted.front().Code);
        CHECK(testing.GetLast().Outcome == StepOutcome::Odd);
        CHECK(testing.GetLast().Notes == std::vector<std::string> { "Key.Pause was heard too" });
        CHECK(testing.ReadReport().find("Key.Pause was heard too") != std::string::npos);
    }

    TEST_CASE("The next key may be down before the last one is up") {
        Testing testing;
        testing.StartKeyboard();
        testing.SkipTo("Press Q");

        testing.Played.HoldKey(KeyCode::Q);
        testing.Played.HoldKey(KeyCode::W);
        testing.Played.LetGoOfKey(KeyCode::Q);
        testing.Played.LetGoOfKey(KeyCode::W);
        CHECK(testing.Test.GetStep()->Title == "Press E");
        CHECK(testing.Test.GetReport().Count(StepOutcome::Worked) == 2);
    }

    TEST_CASE("A device that is heard while its action isn't has failed") {
        Testing testing;
        testing.StartKeyboard();
        testing.SkipTo("Press Q");

        Ref<ActionSet> blocking = CreateRef<ActionSet>();
        blocking->SetBlocks(ActionBlocks::Everything);
        Actions::Push(blocking);

        testing.Played.PressKey(KeyCode::Q);
        testing.Played.Wait(1.0f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Failed);
        CHECK(testing.GetLast().Notes.front().find("The action heard: nothing") == 0);
    }

    TEST_CASE("Each rule of an action is tested, and a player may try again") {
        Testing testing;
        testing.StartKeyboard();
        testing.SkipTo("HOLD Space");

        testing.Played.PressKey(KeyCode::Space);
        testing.Played.Wait(1.0f);
        CHECK(testing.Test.GetStep()->Title.find("HOLD Space") == 0);

        for (float seconds : { 1.0f, 0.05f, 0.05f, 1.0f, 0.05f, 0.05f, 1.6f, 0.05f, 0.05f }) {
            testing.Played.PressKey(KeyCode::Space, seconds);
            testing.Played.Wait(0.2f);
        }

        CHECK(testing.Test.GetReport().Count(StepOutcome::Worked) == 7);
        CHECK(testing.Test.GetStep()->Group == "Together");
    }

    TEST_CASE("A stick that rests too far out has failed") {
        Testing testing;
        testing.Played.Send(GamepadFoundEvent(0, GamepadKind::Xbox));
        testing.Played.MoveGamepad(GamepadCode::LeftStick, { 1.0f, 0.0f });
        testing.Played.MoveGamepad(GamepadCode::LeftStick, { 0.2f, 0.0f });
        testing.Played.Wait(5.0f);

        REQUIRE_FALSE(testing.Test.GetReport().GetResults().empty());
        CHECK(testing.GetLast().Outcome == StepOutcome::Failed);
    }

    TEST_CASE("A push the wrong way first doesn't block the right one") {
        Testing testing;
        testing.StartGamepad(GamepadKind::PlayStation);

        for (auto [title, input] : { std::pair("Push the DPad UP", GamepadCode::DPad), std::pair("Push the Left Stick UP", GamepadCode::LeftStick) }) {
            testing.SkipTo(title);
            for (Vec2f push : { Vec2f(1.0f, 0.0f), Vec2f(0.0f, 0.0f), Vec2f(0.0f, 1.0f), Vec2f(0.0f, 0.0f) })
                testing.Played.MoveGamepad(input, push);

            CHECK(testing.GetLast().Title == title);
            CHECK(testing.GetLast().Outcome == StepOutcome::Worked);
        }
    }

    TEST_CASE("A stick let go before the gamepad is gone is odd, but not a failure") {
        Testing testing;
        testing.StartGamepad(GamepadKind::PlayStation);
        testing.SkipTo("Hold the LEFT STICK up");

        testing.Played.MoveGamepad(GamepadCode::LeftStick, { 0.0f, 1.0f });
        testing.Played.MoveGamepad(GamepadCode::LeftStick, { 0.0f, 0.0f });
        testing.Played.Send(GamepadLostEvent(0));
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Odd);
    }

    TEST_CASE("Losing a gamepad cancels what it held, and it may come back with another number") {
        Testing testing;
        testing.StartGamepad(GamepadKind::PlayStation);
        testing.SkipTo("Hold the LEFT STICK up");

        testing.Played.MoveGamepad(GamepadCode::LeftStick, { 0.0f, 1.0f });
        testing.Played.Send(GamepadLostEvent(0));
        testing.Played.Send(GamepadInputEvent(0, GamepadCode::LeftStick, { 0.0f, 0.0f }));
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);

        testing.Played.Send(GamepadFoundEvent(1, GamepadKind::PlayStation));
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Odd);

        testing.Played.MoveGamepad(GamepadCode::South, { 1.0f, 0.0f }, 1);
        testing.Played.MoveGamepad(GamepadCode::South, { 0.0f, 0.0f }, 1);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);
        CHECK_FALSE(testing.Test.GetStep());
        CHECK(testing.Test.GetReport().IsTested("PlayStation gamepad"));
    }

    TEST_CASE("Another app in front takes the keys away") {
        Testing testing;
        testing.StartKeyboard();
        testing.SkipTo("and click on another app");

        testing.Played.HoldKey(KeyCode::LeftShift);
        testing.Played.Send(WindowLostFocusEvent());
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);

        testing.Played.Send(WindowFocusEvent());
        testing.Played.PressKey(KeyCode::Space);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);
        CHECK_FALSE(testing.Test.GetStep());
    }

    TEST_CASE("A gamepad is heard behind another app, but its actions aren't") {
        Testing testing;
        testing.StartGamepad(GamepadKind::Xbox);
        testing.SkipTo("and click on another app");

        testing.Played.MoveGamepad(GamepadCode::South, { 1.0f, 0.0f });
        testing.Played.Send(WindowLostFocusEvent());
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);

        testing.Played.MoveGamepad(GamepadCode::South, { 0.0f, 0.0f });
        testing.Played.PressGamepad(GamepadCode::South);
        testing.Played.PressGamepad(GamepadCode::South);
        testing.Played.Send(WindowFocusEvent());
        testing.Played.Wait(0.1f);
        CHECK(testing.GetLast().Outcome == StepOutcome::Worked);
        CHECK(testing.Test.GetStep()->Title.find("Click back here") == 0);
    }

    TEST_CASE("The mouse is heard in each direction") {
        Testing testing;
        testing.Test.Start({ &ControlSurface::Find(InputCode::DeviceKind::Mouse) });
        testing.SkipTo("Move the mouse RIGHT");

        for (Vec2f to : { Vec2f(100.0f, 300.0f), Vec2f(300.0f, 300.0f), Vec2f(100.0f, 300.0f), Vec2f(100.0f, 100.0f), Vec2f(100.0f, 300.0f) }) {
            testing.Played.Send(MouseMovedEvent(to));
            testing.Played.Wait(0.1f);
        }

        CHECK(testing.Test.GetReport().Count(StepOutcome::Worked) == 4);
    }

    TEST_CASE("Parts a device doesn't have are skipped together") {
        Testing testing;
        testing.StartKeyboard();
        testing.SkipTo("Press Num Lock");
        testing.Test.SkipGroup();

        CHECK(testing.Test.GetStep()->Group == "Rare keys");
        CHECK(testing.Test.GetReport().Count(StepOutcome::Failed) == 0);
    }
}
