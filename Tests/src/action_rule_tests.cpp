#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <string>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include <Events/Events.h>
#include <Events/KeyEvent.h>
#include <Events/WindowEvent.h>

#include "test_keys.h"

using namespace Thane;

namespace {
    StrKey( Act );

    constexpr float s_Frame = 0.125f;

    using Moments = std::vector<ActionMoment>;

    constexpr ActionMoment Started   = ActionMoment::Started;
    constexpr ActionMoment Ongoing   = ActionMoment::Ongoing;
    constexpr ActionMoment Triggered = ActionMoment::Triggered;
    constexpr ActionMoment Stopped   = ActionMoment::Stopped;
    constexpr ActionMoment Canceled  = ActionMoment::Canceled;

    struct Player {
        explicit Player(const ActionWhen& when) {
            World->Add({ StrKey::Act, { KeyCode::E }, when });

            Actions::Reset();
            Actions::Push(World);
            Wait(1);
        }

        ~Player() { Actions::Reset(); }

        void Press() {
            KeyPressedEvent press((int)KeyCode::E, 0);
            Actions::OnEvent(press);
        }

        void Release() {
            KeyReleasedEvent release((int)KeyCode::E);
            Actions::OnEvent(release);
        }

        void Wait(int frames) {
            for (int i = 0; i < frames; i++)
                Actions::Update(s_Frame);
        }

        void Hold(int frames) {
            Press();
            Wait(frames);
            Release();
            Wait(1);
        }

        Moments Heard() { return std::exchange(m_Heard, {}); }

        Ref<ActionSet> World = CreateRef<ActionSet>();
        ActionEvent Last;

    private:
        Moments m_Heard;

        Listener m_OnAction = Events::Listen<ActionEvent>([this](const ActionEvent& event) {
            Last = event;

            bool isRepeatedOngoing = event.Moment == Ongoing && !m_Heard.empty() && m_Heard.back() == Ongoing;
            if (!isRepeatedOngoing)
                m_Heard.push_back(event.Moment);
        });
    };
}

TEST_SUITE("ActionRules") {
    TEST_CASE("Press counts at once") {
        Player player({});
        player.Hold(3);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Stopped });
    }

    TEST_CASE("Hold counts when held long enough") {
        Player player(ActionWhen::Hold(0.5f));

        SUBCASE("Long enough") {
            player.Hold(8);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Ongoing, Stopped });
        }

        SUBCASE("Let go early") {
            player.Hold(2);
            CHECK(player.Heard() == Moments { Started, Ongoing, Canceled });
        }

        SUBCASE("Reached and let go in the same frame") {
            player.Hold(4);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Stopped });
        }
    }

    TEST_CASE("The progress of a Hold goes from 0 to 1 and stays there") {
        Player player(ActionWhen::Hold(0.5f));
        CHECK(Actions::GetProgress(StrKey::Act) == 0.0f);

        player.Press();
        player.Wait(1);
        CHECK(player.Last.Progress == 0.0f);

        player.Wait(1);
        CHECK(player.Last.Progress == 0.25f);
        CHECK(Actions::GetProgress(StrKey::Act) == 0.25f);

        SUBCASE("Held") {
            player.Wait(6);
            CHECK(player.Last.Progress == 1.0f);
            player.Release();
        }

        SUBCASE("Its set turned off in the frame that would reach it") {
            Actions::Pop(player.World);
            Actions::Update(1.0f);
            CHECK(player.Last.Moment == Canceled);
            CHECK(player.Last.Progress == 1.0f);
        }

        player.Wait(1);
        CHECK(Actions::GetProgress(StrKey::Act) == 0.0f);
    }

    TEST_CASE("Tap counts when let go in time") {
        Player player(ActionWhen::Tap(0.25f));

        SUBCASE("In time") {
            player.Hold(1);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Stopped });
        }

        SUBCASE("Within one frame") {
            player.Press();
            player.Release();
            player.Wait(1);
            CHECK(player.Heard() == Moments { Started, Triggered, Stopped });
        }

        SUBCASE("Too late, then again in time") {
            player.Press();
            player.Wait(5);
            CHECK(player.Heard() == Moments { Started, Ongoing, Canceled });
            CHECK(player.Last.HeldTime == 0.25f);
            CHECK_FALSE(Actions::IsHeld(StrKey::Act));

            player.Release();
            player.Wait(1);
            CHECK(player.Heard().empty());

            player.Hold(1);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Stopped });
        }
    }

    TEST_CASE("DoubleTap counts on a second press in time") {
        Player player(ActionWhen::DoubleTap(0.5f));

        SUBCASE("In time, and held") {
            player.Hold(1);
            CHECK(Actions::IsHeld(StrKey::Act));

            player.Hold(8);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Ongoing, Stopped });
        }

        SUBCASE("Pressed once") {
            player.Hold(1);
            player.Wait(5);
            CHECK(player.Heard() == Moments { Started, Ongoing, Canceled });
        }

        SUBCASE("Held too long") {
            player.Hold(6);
            CHECK(player.Heard() == Moments { Started, Ongoing, Canceled });
        }

        SUBCASE("The second press too late starts again") {
            player.Hold(1);
            player.Wait(5);
            player.Heard();

            player.Hold(1);
            player.Hold(1);
            CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Ongoing, Stopped });
        }
    }

    TEST_CASE("Repeat counts at once, waits, and then counts again and again") {
        Player player(ActionWhen::Repeat(0.5f, 0.25f));

        SUBCASE("Held") {
            player.Hold(7);
            CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Triggered, Ongoing, Triggered, Ongoing, Stopped });

            player.Hold(5);
            CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Triggered, Ongoing, Stopped });
        }

        SUBCASE("A short press counts once") {
            player.Hold(3);
            CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Stopped });
        }

        SUBCASE("A long frame counts once, and the next one comes on time") {
            player.Press();
            player.Wait(1);
            player.Heard();

            Actions::Update(0.875f);
            CHECK(player.Heard() == Moments { Triggered, Ongoing });

            player.Wait(1);
            CHECK(player.Heard() == Moments { Triggered, Ongoing });
        }
    }

    TEST_CASE("A new direction counts at once and begins the repeats again, and letting one go doesn't") {
        Actions::Reset();
        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->Add({ StrKey::Act, ActionKind::Axis2D, { TestKeys::WASD }, ActionWhen::Repeat(0.5f, 0.25f) });
        Actions::Push(menu);

        auto countAfter = [](KeyCode key, bool isDown) {
            KeyPressedEvent press((int)key, 0);
            KeyReleasedEvent release((int)key);
            Actions::OnEvent(isDown ? (Event&)press : (Event&)release);
            Actions::Update(s_Frame);
            return Actions::WasTriggered(StrKey::Act);
        };
        auto framesUntilNext = [] {
            for (int frames = 1; frames < 20; frames++) {
                Actions::Update(s_Frame);
                if (Actions::WasTriggered(StrKey::Act))
                    return frames;
            }
            return 0;
        };

        CHECK(countAfter(KeyCode::S, true));
        Actions::Update(s_Frame);
        CHECK(countAfter(KeyCode::D, true));
        CHECK_FALSE(countAfter(KeyCode::S, false));
        CHECK(framesUntilNext() == 3);

        CHECK(countAfter(KeyCode::W, true));
        CHECK_FALSE(countAfter(KeyCode::D, false));
        CHECK(Actions::GetHeldTime(StrKey::Act) == 8 * s_Frame);
        CHECK(framesUntilNext() == 3);

        Actions::Reset();
    }

    TEST_CASE("Repeat works for an axis, with its value") {
        Actions::Reset();
        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->Add({ StrKey::Act, ActionKind::Axis, { ActionInput::Axis(KeyCode::Up, KeyCode::Down) }, ActionWhen::Repeat(0.25f, 0.125f) });
        Actions::Push(menu);

        float moved = 0.0f;
        Listener onMove = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Moment == Triggered)
                moved += event.Axis;
        });

        KeyPressedEvent press((int)KeyCode::Up, 0);
        Actions::OnEvent(press);
        for (int i = 0; i < 5; i++)
            Actions::Update(s_Frame);
        CHECK(moved == -4.0f);

        Actions::Reset();
    }

    TEST_CASE("Toggle begins with one press and stops with the next") {
        Player player(ActionWhen::Toggle());
        player.Hold(2);
        player.Wait(3);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing });
        CHECK(Actions::IsHeld(StrKey::Act));
        CHECK(Actions::GetHeldTime(StrKey::Act) == 5 * s_Frame);

        player.Hold(2);
        CHECK(player.Heard() == Moments { Stopped });
        CHECK_FALSE(Actions::IsHeld(StrKey::Act));

        player.Hold(1);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing });
    }

    TEST_CASE("A Toggle that a menu canceled stays off when the menu closes") {
        Player player(ActionWhen::Toggle());
        player.Hold(1);

        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->SetBlocks(ActionBlocks::Everything);
        Actions::Push(menu);
        player.Wait(1);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Canceled });

        Actions::Pop(menu);
        player.Wait(1);
        CHECK(player.Heard().empty());

        player.Hold(1);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing });
    }

    TEST_CASE("Whatever takes the input away cancels an action once, also when no key is down") {
        ActionWhen when;
        SUBCASE("Hold") { when = ActionWhen::Hold(0.5f); }
        SUBCASE("Tap") { when = ActionWhen::Tap(0.5f); }
        SUBCASE("DoubleTap") { when = ActionWhen::DoubleTap(0.5f); }
        SUBCASE("Repeat") { when = ActionWhen::Repeat(2.0f, 1.0f); }
        SUBCASE("Toggle") { when = ActionWhen::Toggle(); }

        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->SetBlocks(ActionBlocks::Everything);

        Ref<ActionSet> sameAction = CreateRef<ActionSet>();
        sameAction->Add({ StrKey::Act, { KeyCode::F } });

        const std::map<std::string, std::function<void(Player&)>> ways = {
            { "Its set turned off", [](Player& player) { Actions::Pop(player.World); } },
            { "Focus lost", [](Player&) { WindowLostFocusEvent lostFocus; Actions::OnEvent(lostFocus); } },
            { "A menu", [&](Player&) { Actions::Push(menu); } },
            { "The same action in a set above", [&](Player&) { Actions::Push(sameAction); } }
        };

        bool goesOnWithoutKey = when.Rule == ActionRule::DoubleTap || when.Rule == ActionRule::Toggle;
        Moments expected = when.CountsAtOnce() ? Moments { Started, Triggered, Ongoing, Canceled } : Moments { Started, Ongoing, Canceled };

        for (const auto& [way, takeAway] : ways) {
            for (bool isLetGo : { false, true }) {
                if (isLetGo && !goesOnWithoutKey)
                    continue;

                CAPTURE(way);
                CAPTURE(isLetGo);

                Player player(when);
                player.Press();
                if (isLetGo)
                    player.Release();
                player.Wait(1);

                takeAway(player);
                player.Wait(1);
                CHECK(player.Heard() == expected);

                player.Wait(8);
                CHECK(player.Heard().empty());
            }
        }
    }

    TEST_CASE("A set that takes nothing away leaves an action between two presses alone") {
        Player player(ActionWhen::DoubleTap(0.5f));
        player.Hold(1);

        Ref<ActionSet> above = CreateRef<ActionSet>();
        above->Add({ "Other", { KeyCode::F } });
        Actions::Push(above);

        player.Hold(1);
        CHECK(player.Heard() == Moments { Started, Ongoing, Triggered, Ongoing, Stopped });
    }

    TEST_CASE("Two actions on one key each count by their own rule") {
        Actions::Reset();
        Ref<ActionSet> world = CreateRef<ActionSet>();
        world->Add({ "Jab", { KeyCode::E }, ActionWhen::Tap(0.25f) });
        world->Add({ "HeavyHit", { KeyCode::E }, ActionWhen::Hold(0.5f) });
        Actions::Push(world);

        KeyPressedEvent press((int)KeyCode::E, 0);
        KeyReleasedEvent release((int)KeyCode::E);

        Actions::OnEvent(press);
        Actions::OnEvent(release);
        Actions::Update(s_Frame);
        CHECK(Actions::WasTriggered("Jab"));
        CHECK(Actions::WasCanceled("HeavyHit"));

        Actions::OnEvent(press);
        for (int i = 0; i < 5; i++)
            Actions::Update(s_Frame);
        CHECK(Actions::WasTriggered("HeavyHit"));
        CHECK_FALSE(Actions::IsHeld("Jab"));

        Actions::Reset();
    }

    TEST_CASE("A rule that can't work counts as Press") {
        Player player(ActionWhen::Hold(0.0f));
        player.Hold(1);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Stopped });

        Ref<ActionSet> above = CreateRef<ActionSet>();
        above->Add({ "Steer", ActionKind::Axis, { ActionInput::Axis(KeyCode::Q, KeyCode::E) }, ActionWhen::Hold(0.5f) });
        Actions::Push(above);
        player.Hold(1);
        CHECK(player.Heard() == Moments { Started, Triggered, Ongoing, Stopped });
    }

    TEST_CASE("A menu opened by a Hold comes before anything else that would count in that frame") {
        Player player(ActionWhen::Hold(0.5f));
        player.World->Add({ "Skip", { KeyCode::Space }, ActionWhen::Hold(0.5f) });
        player.World->Add({ "Attack", { KeyCode::Q } });
        Actions::Pop(player.World);
        Actions::Push(player.World);
        player.Wait(1);

        Ref<ActionSet> menu = CreateRef<ActionSet>();
        menu->SetBlocks(ActionBlocks::Everything);
        Listener openMenu = Events::Listen<ActionEvent>([&](const ActionEvent& event) {
            if (event.Is(StrKey::Act) && event.Moment == Triggered)
                Actions::Push(menu);
        });

        KeyPressedEvent skip((int)KeyCode::Space, 0);
        KeyPressedEvent attack((int)KeyCode::Q, 0);
        player.Press();
        Actions::OnEvent(skip);
        player.Wait(4);
        Actions::OnEvent(attack);
        player.Wait(1);

        CHECK(Actions::WasTriggered(StrKey::Act));
        CHECK_FALSE(Actions::WasTriggered("Skip"));
        CHECK(Actions::WasCanceled("Skip"));
        CHECK_FALSE(Actions::WasStarted("Attack"));
    }
}
