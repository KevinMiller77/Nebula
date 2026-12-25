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
            Scenes::SetTransition(Transition);
            Scenes::Start();
            RunFrame();
        }

        ~Game() {
            Scenes::Shutdown();
            Actions::Reset();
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
    TEST_CASE("The start needs none, and a switch waits until all is covered") {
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

    TEST_CASE("Another switch is refused until the new scene is uncovered") {
        Game game;
        CHECK(Scenes::Switch(Str::House));
        Game::RunFrame();

        WarningLog log;
        for (int frame = 0; frame < 4; frame++) {
            CHECK_FALSE(Scenes::Switch(Str::Town));
            Game::RunFrame();
        }

        CHECK(log.Warnings.size() == 4);
        CHECK(Scenes::Switch(Str::Town));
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
