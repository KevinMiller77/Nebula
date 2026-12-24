#include <doctest/doctest.h>

#include <type_traits>

#include <Thane.h>

#include "test_keys.h"

using namespace Thane;

namespace {
    Str( Move   );
    Str( Attack );
    Str( Shoot  );

    std::vector<std::string> s_Heard;

    class Fighter : public ScriptableEntity, public EventListener<Triggered<Str::Attack, Str::Move>, Started<Str::Shoot>, Stopped<Str::Shoot>> {
        void OnEvent(const Triggered<Str::Attack, Str::Move>& action) override { s_Heard.push_back(action.Is(Str::Attack) ? "swing" : "walk"); }
        void OnEvent(const Started<Str::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Stopped<Str::Shoot>& action) override { s_Heard.push_back("fire"); }
    };

    static_assert(std::is_same_v<StartedListener<Str::Shoot>, EventListener<Started<Str::Shoot>>>);
    static_assert(std::is_same_v<OngoingListener<Str::Shoot>, EventListener<Ongoing<Str::Shoot>>>);
    static_assert(std::is_same_v<TriggeredListener<Str::Shoot>, EventListener<Triggered<Str::Shoot>>>);
    static_assert(std::is_same_v<StoppedListener<Str::Shoot>, EventListener<Stopped<Str::Shoot>>>);
    static_assert(std::is_same_v<CanceledListener<Str::Shoot>, EventListener<Canceled<Str::Shoot>>>);

    using EveryMoment = EventListener<Started<Str::Shoot>, Ongoing<Str::Shoot>, Triggered<Str::Shoot>, Stopped<Str::Shoot>, Canceled<Str::Shoot>>;
    static_assert(std::is_base_of_v<EveryMoment, ActionListener<Str::Shoot>>);

    class Archer : public ScriptableEntity,
                   public StartedListener<Str::Shoot>,
                   public OngoingListener<Str::Shoot>,
                   public TriggeredListener<Str::Attack, Str::Shoot>,
                   public StoppedListener<Str::Shoot>,
                   public CanceledListener<Str::Shoot> {

        void OnEvent(const Started<Str::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Ongoing<Str::Shoot>& action) override { s_Heard.push_back("aim"); }
        void OnEvent(const Triggered<Str::Attack, Str::Shoot>& action) override { s_Heard.push_back(action.Is(Str::Attack) ? "swing" : "ready"); }
        void OnEvent(const Stopped<Str::Shoot>& action) override { s_Heard.push_back("fire"); }
        void OnEvent(const Canceled<Str::Shoot>& action) override { s_Heard.push_back("put away"); }
    };

    class Bow : public ScriptableEntity, public ActionListener<Str::Shoot>, public ActionListener<Str::Attack, Str::Move> {
        void OnEvent(const Started<Str::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Stopped<Str::Shoot>& action) override { s_Heard.push_back("fire"); }

        void OnEvent(const Triggered<Str::Attack, Str::Move>& action) override { s_Heard.push_back(action.Is(Str::Attack) ? "swing" : "walk"); }
    };

    class Sword : public ScriptableEntity {
        void OnCreate() override {
            Listen(Str::Attack, ActionMoment::Triggered, &Sword::Swing);
            Listen(Str::Attack, ActionMoment::Stopped, [](const ActionEvent& action) { s_Heard.push_back("rest " + std::to_string((int)action.HeldTime)); });
            Listen(&Sword::OnMove);
        }

        void Swing() { s_Heard.push_back("swing"); }
        void OnMove(const Canceled<Str::Move>& action) { s_Heard.push_back("stand"); }
    };

    struct Game {
        Game() {
            Ref<ActionSet> world = CreateRef<ActionSet>();
            world->Add({ Str::Move, ActionKind::Axis2D, { TestKeys::WASD } });
            world->Add({ Str::Attack, { KeyCode::Space } });
            world->Add({ Str::Shoot, { KeyCode::Q } });

            Actions::Reset();
            Actions::Push(world);
            Actions::Update(0.0f);

            World->OnPlay();
            s_Heard.clear();
        }

        ~Game() {
            World->OnStop();
            Actions::Reset();
        }

        template<typename Script>
        Entity Add() {
            Entity entity = World->CreateEntity("Player");
            entity.AddComponent<NativeScriptComponent>().Bind<Script>();
            World->OnFixedUpdateRuntime(1.0f / 60.0f);
            return entity;
        }

        std::vector<std::string> Tap(KeyCode key) {
            KeyPressedEvent press((int)key, 0);
            KeyReleasedEvent release((int)key);
            Actions::OnEvent(press);
            Actions::Update(1.0f);
            Actions::OnEvent(release);
            Actions::Update(1.0f);
            return std::exchange(s_Heard, {});
        }

        Ref<Scene> World = CreateRef<Scene>(RenderPassSpecification());
    };

    using Heard = std::vector<std::string>;
}

TEST_SUITE("ActionMoments") {
    TEST_CASE("A script hears the moments in its list, each in its own function") {
        Game game;
        Entity fighter = game.Add<Fighter>();

        CHECK(game.Tap(KeyCode::Space) == Heard { "swing" });
        CHECK(game.Tap(KeyCode::W) == Heard { "walk" });
        CHECK(game.Tap(KeyCode::Q) == Heard { "draw", "fire" });

        game.World->RemoveEntity(fighter);
        CHECK(game.Tap(KeyCode::Space).empty());
    }

    TEST_CASE("Each moment has a short name to listen with, and a script can have them all") {
        Game game;
        Entity archer = game.Add<Archer>();

        CHECK(game.Tap(KeyCode::Q) == Heard { "draw", "ready", "aim", "fire" });
        CHECK(game.Tap(KeyCode::Space) == Heard { "swing" });

        KeyPressedEvent press((int)KeyCode::Q, 0);
        WindowLostFocusEvent lostFocus;
        Actions::OnEvent(press);
        Actions::OnEvent(lostFocus);
        Actions::Update(1.0f);
        CHECK(s_Heard == Heard { "draw", "ready", "put away" });

        s_Heard.clear();
        game.World->RemoveEntity(archer);
        CHECK(game.Tap(KeyCode::Q).empty());
    }

    TEST_CASE("A script can listen to a whole action and write only the moments it needs") {
        Game game;
        Entity bow = game.Add<Bow>();

        CHECK(game.Tap(KeyCode::Q) == Heard { "draw", "fire" });
        CHECK(game.Tap(KeyCode::Space) == Heard { "swing" });
        CHECK(game.Tap(KeyCode::W) == Heard { "walk" });

        game.World->RemoveEntity(bow);
        CHECK(game.Tap(KeyCode::Q).empty());
    }

    TEST_CASE("A script listens by name, or by the type its method takes") {
        Game game;
        game.Add<Sword>();
        CHECK(game.Tap(KeyCode::Space) == Heard { "swing", "rest 1" });

        KeyPressedEvent press((int)KeyCode::W, 0);
        WindowLostFocusEvent lostFocus;
        Actions::OnEvent(press);
        Actions::OnEvent(lostFocus);
        Actions::Update(1.0f);
        CHECK(s_Heard == Heard { "stand" });
    }

    TEST_CASE("Anything can listen with a type, until its listener is gone") {
        Game game;
        {
            Listener listener = Events::Listen<Ongoing<Str::Attack>>([](const Ongoing<Str::Attack>& action) { s_Heard.push_back("hold"); });
            CHECK(game.Tap(KeyCode::Space) == Heard { "hold" });
        }
        CHECK(game.Tap(KeyCode::Space).empty());
    }
}
