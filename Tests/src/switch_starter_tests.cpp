#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <thread>

#include <Platform/HID/SwitchStarter.h>

#include "error_log.h"
#include "sent_inputs.h"
#include "switch_pad.h"

using namespace Thane;

namespace {
    const void* const Handle = "gamepad";

    const StickRange HalfRange = { { 2000, 2000 }, { 1000, 1000 }, { 1000, 1000 } };

    struct Starting {
        void Begin() {
            Starter.Begin(Handle, { Switch2Pro }, [this]() -> std::optional<StickRanges> {
                Tries++;
                return CanStart ? std::optional(StickRanges { HalfRange, HalfRange }) : std::nullopt;
            });
        }

        bool WaitUntil(const std::function<bool()>& isMet) {
            for (int i = 0; i < 2000 && !isMet(); i++) {
                Starter.AddStarted(Gamepads, 0.0f);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return isMet();
        }

        bool WaitForGamepad() {
            return WaitUntil([this] { return Gamepads.IsKnown(Handle); });
        }

        float ReadLeftStick() {
            Gamepads.AddReport(Handle, HoldSwitchSouth(PackPlace(2500, 2000), PackPlace(2000, 2000)));

            SentInputs sent;
            std::vector<int> lost;
            FoundGamepads found;
            Gamepads.SendInputs(CollectInto(sent, lost, found));
            REQUIRE_FALSE(sent.empty());
            return sent.front().Amount.X;
        }

        std::atomic<int> Tries = 0;
        std::atomic<bool> CanStart = true;
        HidGamepads Gamepads = HidGamepads(4);
        SwitchStarter Starter;
    };
}

TEST_SUITE("SwitchStarter") {
    TEST_CASE("A gamepad is added once it has started, with its own stick ranges") {
        Starting starting;
        starting.Begin();
        CHECK(starting.Starter.IsStarting(Handle));

        REQUIRE(starting.WaitForGamepad());
        CHECK(starting.ReadLeftStick() == 0.5f);
        CHECK_FALSE(starting.Starter.IsStarting(Handle));
    }

    TEST_CASE("A gamepad that can't be started is read with the usual ranges, and tried again after a second") {
        Starting starting;
        starting.CanStart = false;
        starting.Begin();
        REQUIRE(starting.WaitForGamepad());
        CHECK(starting.ReadLeftStick() == doctest::Approx(452 / 1600.0f));

        starting.CanStart = true;
        starting.Starter.AddStarted(starting.Gamepads, 0.9f);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        CHECK(starting.Tries == 1);

        starting.Starter.AddStarted(starting.Gamepads, 0.2f);
        REQUIRE(starting.WaitUntil([&] { return !starting.Starter.IsStarting(Handle); }));
        CHECK(starting.Tries == 2);
        CHECK(starting.ReadLeftStick() == 0.5f);
    }

    TEST_CASE("Trying again and again is an error only once") {
        ErrorLog log;
        Starting starting;
        starting.CanStart = false;
        starting.Begin();

        for (int i = 0; i < 2000 && starting.Tries < 4; i++) {
            starting.Starter.AddStarted(starting.Gamepads, 1.1f);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        CHECK(starting.Tries == 4);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A gamepad that is unplugged while it starts is never added") {
        Starting starting;
        starting.Begin();
        starting.Starter.Cancel(Handle);

        starting.Starter.AddStarted(starting.Gamepads, 2.0f);
        CHECK_FALSE(starting.Gamepads.IsKnown(Handle));
        CHECK(starting.Tries == 1);
    }

    TEST_CASE("Beginning twice starts it once") {
        Starting starting;
        starting.Begin();
        starting.Begin();
        REQUIRE(starting.WaitForGamepad());
        CHECK(starting.Tries == 1);
    }
}
