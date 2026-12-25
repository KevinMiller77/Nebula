#include <doctest/doctest.h>

#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town  );
    Str( House );

    Str( Walk  );
    Str( Jump  );

    constexpr float s_Frame = 0.25f;

    int s_Updates = 0;
    int s_Steps = 0;

    class FrameCounter : public NativeScript {
    protected:
        void OnUpdate(float ts) override { s_Updates++; }
        void OnFixedUpdate(float dt) override { s_Steps++; }
    };

    void BuildCounter(Scene& scene) {
        scene.CreateEntity().AddComponent<NativeScriptComponent>().Bind<FrameCounter>();
    }

    class Sender : public NativeScript {
    protected:
        void OnCreate() override { Scenes::Switch(Str::House); }
    };

    void BuildSender(Scene& scene) {
        scene.CreateEntity().AddComponent<NativeScriptComponent>().Bind<Sender>();
    }

    class HalfSecond : public SceneTransition {
    public:
        HalfSecond() {
            OutSeconds = 0.5f;
            InSeconds = 0.5f;
        }

        void Draw(float covered, const Vec2f& screenSize) override {}
    };

    struct Game {
        Game() {
            Actions::Reset();
            World->Add({ Str::Walk, ActionKind::Axis, { ActionInput::Axis(KeyCode::A, KeyCode::D) } });
            World->Add({ Str::Jump, { KeyCode::Space } });
            Actions::Push(World);

            Scenes::Use({ { Str::Town, BuildCounter }, { Str::House, BuildCounter } }, Scenes::GetID(Str::Town));
            Scenes::Start();
            Scenes::SetTransition(Transition);
            RunFrame();
        }

        ~Game() {
            Scenes::Shutdown();
            Actions::Reset();
        }

        void StartAgain(void (*buildTown)(Scene&)) const {
            Scenes::Shutdown();
            Scenes::Use({ { Str::Town, buildTown }, { Str::House, BuildCounter } }, Scenes::GetID(Str::Town));
            Scenes::SetTransition(Transition);
            Scenes::Start();
        }

        static void RunFrame() {
            s_Updates = s_Steps = 0;
            Actions::Update(s_Frame);
            Scenes::OnFixedUpdate(s_Frame);
            Scenes::OnUpdate(s_Frame);
            Scenes::ApplySwitch();
        }

        static void HoldKey(KeyCode key) {
            KeyPressedEvent pressed((int)key, 0);
            Actions::OnEvent(pressed);
        }

        Ref<HalfSecond> Transition = CreateRef<HalfSecond>();
        Ref<ActionSet> World = CreateRef<ActionSet>();
    };
}

TEST_SUITE("Scene transition") {
    TEST_CASE("The first scene begins covered, if there is a transition by then") {
        Game game;
        game.Transition->NewSceneRuns = false;
        game.StartAgain(BuildCounter);
        Game::HoldKey(KeyCode::D);
        CHECK(Scenes::GetCurrentName() == Str::Town);
        CHECK(Scenes::GetCurrent()->IsPaused());

        for (int frame = 0; frame < 2; frame++) {
            Game::RunFrame();
            CHECK(Actions::GetAxis(Str::Walk) == 0.0f);
            CHECK(s_Updates == 0);
        }

        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);
        CHECK(s_Updates == 1);
    }

    TEST_CASE("A first scene that sends the player on by itself is never seen") {
        Game game;
        Listener entered;
        SUBCASE("In OnCreate") { game.StartAgain(BuildSender); }
        SUBCASE("In SceneEntered") {
            entered = Events::Listen<SceneEntered>([](const SceneEntered& event) {
                if (event.Entry.Reason == EntryReason::Start)
                    Scenes::Switch(Str::House);
            });
            game.StartAgain(BuildCounter);
        }

        CHECK(Scenes::GetCurrentName() == Str::Town);
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
    }

    TEST_CASE("A switch waits until all is covered") {
        Game game;
        CHECK(Scenes::GetCurrentName() == Str::Town);

        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::Town);
        CHECK(s_Updates == 1);
        CHECK(s_Steps == 1);

        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);

        Game::RunFrame();
        CHECK(s_Updates == 1);
    }

    TEST_CASE("The old scene and the new one can stand still meanwhile") {
        Game game;
        game.Transition->OldSceneRuns = false;
        game.Transition->NewSceneRuns = false;
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();

        for (int frame = 0; frame < 4; frame++) {
            Game::RunFrame();
            CHECK(s_Updates == 0);
            CHECK(s_Steps == 0);
            CHECK(Scenes::GetCurrent()->IsPaused() == (frame < 3));
        }

        CHECK(Scenes::GetCurrentName() == Str::House);
        Game::RunFrame();
        CHECK(s_Updates == 1);
        CHECK(s_Steps == 1);
    }

    TEST_CASE("Another switch is refused until the scenes are swapped") {
        Game game;
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();

        WarningLog log;
        for (int frame = 0; frame < 2; frame++) {
            CHECK(Scenes::IsSwitching());
            CHECK_FALSE(Scenes::Switch(Str::Town));
            Game::RunFrame();
        }

        CHECK(log.Warnings.size() == 2);
        CHECK_FALSE(Scenes::IsSwitching());
        CHECK(Scenes::Switch(Str::Town));
    }

    TEST_CASE("A switch while the new scene is uncovered covers it again from there") {
        Game game;
        CHECK(Scenes::Switch(Str::House));
        for (int frame = 0; frame < 4; frame++)
            Game::RunFrame();

        CHECK(Scenes::Switch(Str::Town));
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);

        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::Town);
    }

    TEST_CASE("The next switch decides whether the actions stay off") {
        Game game;
        Game::HoldKey(KeyCode::D);
        CHECK(Scenes::Switch(Str::House));
        for (int frame = 0; frame < 3; frame++)
            Game::RunFrame();

        SUBCASE("Its transition leaves them on") {
            auto open = CreateRef<HalfSecond>();
            open->BlocksActions = false;
            CHECK(Scenes::Switch(Str::Town, { .Transition = open }));
        }
        SUBCASE("It has no transition") {
            Scenes::SetTransition(nullptr);
            CHECK(Scenes::Switch(Str::Town));
        }

        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 0.0f);
        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);
        CHECK(Scenes::GetCurrentName() == Str::Town);
    }

    TEST_CASE("Actions are off meanwhile. A held axis goes on after it, a button has to be pressed again") {
        Game game;
        Game::HoldKey(KeyCode::D);
        Game::HoldKey(KeyCode::Space);
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);

        for (int frame = 0; frame < 4; frame++) {
            Game::RunFrame();
            CHECK(Actions::GetAxis(Str::Walk) == 0.0f);
            CHECK_FALSE(Actions::IsHeld(Str::Jump));
        }

        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);
        CHECK_FALSE(Actions::IsHeld(Str::Jump));
    }

    TEST_CASE("Without a transition, a held button has to be pressed again too") {
        Game game;
        Scenes::SetTransition(nullptr);
        Game::HoldKey(KeyCode::Space);
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();
        CHECK(Actions::IsHeld(Str::Jump));

        Game::RunFrame();
        CHECK_FALSE(Actions::IsHeld(Str::Jump));
    }

    TEST_CASE("Trying again and going to the start can have their own") {
        Game game;
        Ref<HalfSecond> own = CreateRef<HalfSecond>();
        own->OutSeconds = 0.0f;
        own->InSeconds = 0.0f;

        for (bool isReload : { true, false }) {
            bool isTaken = isReload ? Scenes::Reload(own) : Scenes::SwitchToStart(own);
            CHECK(isTaken);
            Game::RunFrame();
            Game::RunFrame();

            EntryReason reason = isReload ? EntryReason::Reload : EntryReason::Start;
            CHECK(Scenes::GetEntry().Reason == reason);
            Game::RunFrame();
        }
    }

    TEST_CASE("A transition can leave the actions on") {
        Game game;
        game.Transition->BlocksActions = false;
        Game::HoldKey(KeyCode::D);
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();
        Game::RunFrame();
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);
    }

    TEST_CASE("One switch can have its own, also one that takes no time") {
        Game game;
        Ref<HalfSecond> own = CreateRef<HalfSecond>();
        own->OutSeconds = 0.0f;
        own->InSeconds = 0.0f;

        CHECK(Scenes::Switch(Str::House, { .Transition = own }));
        Game::RunFrame();
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);

        Game::RunFrame();
        CHECK(Scenes::Switch(Str::Town));
        Game::RunFrame();
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
    }

    TEST_CASE("Closing the app in the middle ends it") {
        Game game;
        Game::HoldKey(KeyCode::D);
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();

        Scenes::Shutdown();
        Actions::Update(s_Frame);
        CHECK(Actions::GetAxis(Str::Walk) == 1.0f);
    }
}
