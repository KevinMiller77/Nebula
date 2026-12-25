#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

#include <Thane.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town    );
    Str( House   );

    Str( World   );
    Str( Boat    );
    Str( Explore );
    Str( Menu    );
    Str( Talk    );

    constexpr float s_Frame = 1.0f / 60.0f;

    using Heard = std::vector<std::string>;
    Heard s_Log;

    class State : public AppState {
    public:
        State(const std::string& name) : AppState(name) {}

        void OnAttach() override {
            s_Log.push_back("+" + GetName());
            if (OnStart)
                OnStart();
        }

        void OnDetach() override { s_Log.push_back("-" + GetName()); }
        void OnUpdate(float ts) override { s_Log.push_back(GetName()); }
        void OnFixedUpdate(float dt) override { s_Log.push_back("=" + GetName()); }
        void OnImGuiRender() override { s_Log.push_back("#" + GetName()); }

        void OnPlatformEvent(Event& event) override {
            s_Log.push_back("?" + GetName());
            if (HandlesEvents)
                event.Handle();
        }

        std::function<void()> OnStart;
        bool HandlesEvents = false;
    };

    class PausedState : public State {
    public:
        PausedState() : State(Str::Menu) { PausesBelow = true; }
    };

    Ref<ActionSet> MakeSet(const std::string& name, KeyCode key) {
        Ref<ActionSet> set = CreateRef<ActionSet>();
        set->SetCodeName(name);
        set->Add({ name, { key } });

        return set;
    }

    struct Stack {
        Stack() { Actions::Reset(); s_Log.clear(); }

        ~Stack() {
            AppStates::Shutdown();
            Scenes::Shutdown();
            Actions::Reset();
        }

        static Heard RunFrame() {
            s_Log.clear();
            Actions::Update(s_Frame);
            Scenes::OnUpdate(s_Frame);
            AppStates::OnUpdate(s_Frame);
            Scenes::ApplySwitch();
            AppStates::ApplyChanges();

            return s_Log;
        }

        static bool Counts(const std::string& action, KeyCode key) {
            Actions::Update(s_Frame);
            KeyPressedEvent pressed((int)key, 0);
            Actions::OnEvent(pressed);
            Actions::Update(s_Frame);
            bool isHeld = Actions::IsHeld(action);

            KeyReleasedEvent released((int)key);
            Actions::OnEvent(released);
            Actions::Update(s_Frame);

            return isHeld;
        }

        Ref<State> Exploring = CreateRef<State>("Exploring");
        Ref<State> Talking = CreateRef<State>("Talking");
        Ref<PausedState> Paused = CreateRef<PausedState>();
    };
}

TEST_SUITE("App states") {
    TEST_CASE("States are pushed, popped from the middle, swapped and replaced") {
        Stack stack;
        AppStates::Push(stack.Exploring);
        AppStates::Push(stack.Talking);
        CHECK(stack.RunFrame() == Heard { "+Exploring", "+Talking" });
        CHECK(stack.RunFrame() == Heard { "Exploring", "Talking" });

        AppStates::Pop(stack.Exploring);
        CHECK(stack.RunFrame() == Heard { "Exploring", "Talking", "-Exploring" });

        AppStates::Swap(stack.Talking, stack.Exploring);
        stack.RunFrame();
        CHECK(stack.RunFrame() == Heard { "Exploring" });

        AppStates::Push(stack.Talking);
        AppStates::Use({ stack.Paused });
        CHECK(stack.RunFrame() == Heard { "Exploring", "+Talking", "-Talking", "-Exploring", "+Menu" });
        CHECK(AppStates::Has<PausedState>());

        stack.Paused->Close();
        stack.RunFrame();
        CHECK_FALSE(AppStates::Has<PausedState>());
    }

    TEST_CASE("Only the states from the highest pause on are updated") {
        Stack stack;
        AppStates::Use({ stack.Exploring, stack.Paused, stack.Talking });
        stack.RunFrame();
        CHECK(Scenes::IsPaused());
        CHECK(stack.RunFrame() == Heard { "Menu", "Talking" });

        s_Log.clear();
        AppStates::OnFixedUpdate(s_Frame);
        CHECK(s_Log == Heard { "=Menu", "=Talking" });

        s_Log.clear();
        AppStates::OnImGuiRender();
        CHECK(s_Log == Heard { "#Exploring", "#Menu", "#Talking" });
    }

    TEST_CASE("The scene is hidden as long as a state hides what is below") {
        Stack stack;
        stack.Talking->HidesBelow = true;
        AppStates::Use({ stack.Talking, stack.Exploring });
        stack.RunFrame();
        CHECK(AppStates::HidesScene());

        stack.Talking->Close();
        stack.RunFrame();
        CHECK_FALSE(AppStates::HidesScene());
    }

    TEST_CASE("A state is swapped in its place, with its sets") {
        Stack stack;
        stack.Exploring->ActionSets = { MakeSet(Str::Explore, KeyCode::E) };
        stack.Talking->ActionSets = { MakeSet(Str::Talk, KeyCode::T) };
        stack.Paused->Blocks = ActionBlocks::Nothing;
        AppStates::Use({ stack.Exploring, stack.Paused });
        AppStates::Swap(stack.Exploring, stack.Talking);
        stack.RunFrame();
        CHECK(AppStates::GetFromBottom() == std::vector<Ref<AppState>> { stack.Talking, stack.Paused });
        CHECK(stack.Counts(Str::Talk, KeyCode::T));
        CHECK_FALSE(stack.Counts(Str::Explore, KeyCode::E));

        WarningLog log;
        AppStates::Swap(stack.Talking, stack.Paused);
        stack.RunFrame();
        CHECK(log.Warnings.size() == 1);
        CHECK(AppStates::GetFromBottom() == std::vector<Ref<AppState>> { stack.Talking, stack.Paused });
    }

    TEST_CASE("Mistakes change nothing") {
        Stack stack;
        WarningLog warnings;
        AppStates::Push(stack.Exploring);
        AppStates::Push(stack.Exploring);
        AppStates::Pop(stack.Talking);
        AppStates::Swap(stack.Talking, stack.Paused);
        stack.RunFrame();
        CHECK(warnings.Warnings.size() == 2);
        CHECK(stack.RunFrame() == Heard { "Exploring" });

        ErrorLog errors;
        AppStates::Push(nullptr);
        CHECK(errors.Errors.size() == 1);
    }

    TEST_CASE("A state can push another in the same frame, but not forever") {
        Stack stack;
        stack.Exploring->OnStart = [&] { AppStates::Push(stack.Talking); };
        AppStates::Push(stack.Exploring);
        CHECK(stack.RunFrame() == Heard { "+Exploring", "+Talking" });

        ErrorLog errors;
        std::function<void()> pushAnother = [&] {
            Ref<State> next = CreateRef<State>("Next");
            next->OnStart = pushAnother;
            AppStates::Push(next);
        };
        pushAnother();
        stack.RunFrame();
        CHECK(errors.Errors.size() == 1);
        CHECK(AppStates::GetFromBottom().size() == 34);
    }

    TEST_CASE("Two states with one name get a number") {
        Stack stack;
        AppStates::Use({ CreateRef<State>("Talking"), CreateRef<State>("Talking") });
        stack.RunFrame();
        CHECK(AppStates::GetFromBottom()[1]->GetName() == "Talking1");
    }

    TEST_CASE("An event goes from the top down until a state handles it") {
        Stack stack;
        AppStates::Use({ stack.Exploring, stack.Paused, stack.Talking });
        stack.Paused->HandlesEvents = true;
        stack.RunFrame();

        s_Log.clear();
        KeyPressedEvent pressed((int)KeyCode::E, 0);
        AppStates::OnEvent(pressed);
        CHECK(s_Log == Heard { "?Talking", "?Menu" });
    }

    TEST_CASE("A state brings its sets, and one pushed while it is on top goes with it") {
        Stack stack;
        Actions::Push(MakeSet(Str::World, KeyCode::W));
        stack.Exploring->Blocks = ActionBlocks::Nothing;
        stack.Exploring->ActionSets = { MakeSet(Str::Explore, KeyCode::E) };
        stack.Paused->ActionSets = { MakeSet(Str::Menu, KeyCode::M) };

        AppStates::Push(stack.Exploring);
        stack.RunFrame();
        Actions::Push(MakeSet(Str::Boat, KeyCode::B));
        AppStates::Push(stack.Paused);
        stack.RunFrame();
        CHECK(stack.Counts(Str::Menu, KeyCode::M));
        CHECK_FALSE(stack.Counts(Str::Boat, KeyCode::B));
        CHECK_FALSE(stack.Counts(Str::World, KeyCode::W));

        stack.Paused->Close();
        stack.RunFrame();
        CHECK(stack.Counts(Str::Boat, KeyCode::B));
        CHECK(stack.Counts(Str::Explore, KeyCode::E));

        stack.Exploring->Close();
        stack.RunFrame();
        CHECK_FALSE(stack.Counts(Str::Boat, KeyCode::B));
        CHECK(stack.Counts(Str::World, KeyCode::W));
    }

    TEST_CASE("A scene is switched under a pause, and the new one stands still too") {
        Stack stack;
        Scenes::Use({ { Str::Town, [](Scene&) {} }, { Str::House, [](Scene&) {} } }, Scenes::GetID(Str::Town));
        Scenes::Start();
        AppStates::Push(stack.Paused);
        stack.RunFrame();
        CHECK(Scenes::GetCurrent()->IsPaused());

        Scenes::Switch(Str::House);
        stack.RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
        CHECK(Scenes::GetCurrent()->IsPaused());

        stack.Paused->Close();
        stack.RunFrame();
        CHECK_FALSE(Scenes::GetCurrent()->IsPaused());
    }

    TEST_CASE("Closing takes the states off from the top down") {
        Stack stack;
        AppStates::Use({ stack.Exploring, stack.Talking });
        stack.RunFrame();
        s_Log.clear();
        AppStates::Shutdown();
        CHECK(s_Log == Heard { "-Talking", "-Exploring" });
    }
}
