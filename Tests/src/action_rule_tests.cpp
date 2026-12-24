#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Core/ThaneCommon.h>
#include <Events/Events.h>
#include <Events/KeyEvent.h>
#include <Events/WindowEvent.h>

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

    TEST_CASE("Whatever takes the input away cancels a Hold once") {
        Player player(ActionWhen::Hold(0.5f));
        player.Press();
        player.Wait(1);

        Ref<ActionSet> above = CreateRef<ActionSet>();
        WindowLostFocusEvent lostFocus;

        SUBCASE("Its set turned off") { Actions::Pop(player.World); }
        SUBCASE("Focus") { Actions::OnEvent(lostFocus); }
        SUBCASE("A menu") {
            above->SetBlocks(ActionBlocks::Everything);
            Actions::Push(above);
        }
        SUBCASE("The same action in a set above") {
            above->Add({ StrKey::Act, { KeyCode::F } });
            Actions::Push(above);
        }

        player.Wait(1);
        CHECK(player.Heard() == Moments { Started, Ongoing, Canceled });

        player.Wait(8);
        CHECK(player.Heard().empty());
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
