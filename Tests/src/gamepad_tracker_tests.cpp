#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Events/GamepadEvent.h>
#include <Events/GamepadTracker.h>

using namespace Thane;

namespace {
    struct SentInput {
        int Gamepad;
        GamepadCode Input;
        Vec2f Amount;

        bool operator==(const SentInput& other) const { return Gamepad == other.Gamepad && Input == other.Input && Amount == other.Amount; }
    };

    using SentInputs = std::vector<SentInput>;

    struct TrackedGamepads {
        SentInputs Change(int gamepad, const GamepadTracker::Amounts& amounts) {
            SentInputs sent;
            Tracker.SendChanges(gamepad, amounts, Collect(sent));
            return sent;
        }

        SentInputs Release(int gamepad) {
            SentInputs sent;
            Tracker.SendRelease(gamepad, Collect(sent));
            return sent;
        }

        static GamepadTracker::EventCallbackFn Collect(SentInputs& sent) {
            return [&sent](Event& event) {
                auto& input = static_cast<GamepadInputEvent&>(event);
                sent.push_back({ input.GetGamepad(), input.GetInput(), input.GetValue() });
            };
        }

        GamepadTracker Tracker;
    };

    const Vec2f Rest = { 0.0f, 0.0f };
    const Vec2f Pressed = { 1.0f, 0.0f };
}

TEST_SUITE("GamepadTracker") {
    TEST_CASE("Only what changed is sent") {
        TrackedGamepads gamepads;
        CHECK(gamepads.Change(0, { { GamepadCode::South, Rest }, { GamepadCode::LeftStick, Rest } }).empty());

        CHECK(gamepads.Change(0, { { GamepadCode::South, Pressed }, { GamepadCode::LeftStick, Rest } }) == SentInputs { { 0, GamepadCode::South, Pressed } });
        CHECK(gamepads.Change(0, { { GamepadCode::South, Pressed }, { GamepadCode::LeftStick, Rest } }).empty());

        Vec2f downLeft = { -0.5f, -0.25f };
        CHECK(gamepads.Change(0, { { GamepadCode::South, Rest }, { GamepadCode::LeftStick, downLeft } }) ==
              SentInputs { { 0, GamepadCode::South, Rest }, { 0, GamepadCode::LeftStick, downLeft } });

        Vec2f slightlyHigher = { -0.5f, -0.24f };
        CHECK(gamepads.Change(0, { { GamepadCode::LeftStick, slightlyHigher } }) == SentInputs { { 0, GamepadCode::LeftStick, slightlyHigher } });
    }

    TEST_CASE("Two gamepads don't share what they hold") {
        TrackedGamepads gamepads;
        gamepads.Change(0, { { GamepadCode::South, Pressed } });

        CHECK(gamepads.Change(1, { { GamepadCode::South, Pressed } }) == SentInputs { { 1, GamepadCode::South, Pressed } });
        CHECK(gamepads.Release(0) == SentInputs { { 0, GamepadCode::South, Rest } });
        CHECK(gamepads.Change(1, { { GamepadCode::South, Pressed } }).empty());
    }

    TEST_CASE("A gamepad that is gone lets go of what it held, and starts at rest when it is back") {
        TrackedGamepads gamepads;
        gamepads.Change(0, { { GamepadCode::South, Pressed }, { GamepadCode::East, Rest }, { GamepadCode::LeftStick, { 0.5f, 0.25f } } });

        CHECK(gamepads.Release(0) == SentInputs { { 0, GamepadCode::South, Rest }, { 0, GamepadCode::LeftStick, Rest } });
        CHECK(gamepads.Release(0).empty());

        CHECK(gamepads.Change(0, { { GamepadCode::South, Pressed } }) == SentInputs { { 0, GamepadCode::South, Pressed } });
    }

    TEST_CASE("An input that is left out stays as it was") {
        TrackedGamepads gamepads;
        gamepads.Change(0, { { GamepadCode::South, Pressed } });

        CHECK(gamepads.Change(0, { { GamepadCode::East, Rest } }).empty());
        CHECK(gamepads.Release(0) == SentInputs { { 0, GamepadCode::South, Rest } });
    }
}
