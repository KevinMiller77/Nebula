#include <doctest/doctest.h>

#include "sent_inputs.h"

using namespace Thane;

namespace {
    struct TrackedGamepads {
        SentInputs Change(int gamepad, const GamepadTracker::Amounts& amounts) {
            SentInputs sent;
            Tracker.SendChanges(gamepad, amounts, CollectInto(sent, Lost));
            return sent;
        }

        SentInputs Lose(int gamepad) {
            SentInputs sent;
            Tracker.SendLost(gamepad, CollectInto(sent, Lost));
            return sent;
        }

        GamepadTracker Tracker;
        std::vector<int> Lost;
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
        CHECK(gamepads.Lose(0) == SentInputs { { 0, GamepadCode::South, Rest } });
        CHECK(gamepads.Change(1, { { GamepadCode::South, Pressed } }).empty());
    }

    TEST_CASE("A gamepad that is gone lets go of what it held, and starts at rest when it is back") {
        TrackedGamepads gamepads;
        gamepads.Change(0, { { GamepadCode::South, Pressed }, { GamepadCode::East, Rest }, { GamepadCode::LeftStick, { 0.5f, 0.25f } } });

        CHECK(gamepads.Lose(0) == SentInputs { { 0, GamepadCode::South, Rest }, { 0, GamepadCode::LeftStick, Rest } });
        CHECK(gamepads.Lose(0).empty());
        CHECK(gamepads.Lost == std::vector<int> { 0 });

        CHECK(gamepads.Change(0, { { GamepadCode::South, Pressed } }) == SentInputs { { 0, GamepadCode::South, Pressed } });
    }

    TEST_CASE("An input that is left out stays as it was") {
        TrackedGamepads gamepads;
        gamepads.Change(0, { { GamepadCode::South, Pressed } });

        CHECK(gamepads.Change(0, { { GamepadCode::East, Rest } }).empty());
        CHECK(gamepads.Lose(0) == SentInputs { { 0, GamepadCode::South, Rest } });
    }

    TEST_CASE("A gamepad is lost before it lets go, also when it holds nothing, but not when there was none") {
        GamepadTracker tracker;
        std::vector<EventType> types;
        auto collect = [&](Event& event) { types.push_back(event.GetEventType()); };

        tracker.SendLost(0, collect);
        CHECK(types.empty());

        tracker.SendChanges(0, { { GamepadCode::South, Rest } }, collect);
        tracker.SendLost(0, collect);
        CHECK(types == std::vector<EventType> { EventType::GamepadLost });

        tracker.SendChanges(0, { { GamepadCode::South, Pressed } }, collect);
        types.clear();
        tracker.SendLost(0, collect);
        CHECK(types == std::vector<EventType> { EventType::GamepadLost, EventType::GamepadInput });
    }
}
