#include <doctest/doctest.h>

#include <type_traits>

#include <Thane.h>

#include "test_keys.h"

using namespace Thane;

namespace {
    StrKey( Move   );
    StrKey( Attack );
    StrKey( Shoot  );

    std::vector<std::string> s_Heard;

    class Fighter : public ScriptableEntity, public EventListener<Triggered<StrKey::Attack, StrKey::Move>, Started<StrKey::Shoot>, Stopped<StrKey::Shoot>> {
        void OnEvent(const Triggered<StrKey::Attack, StrKey::Move>& action) override { s_Heard.push_back(action.Is(StrKey::Attack) ? "swing" : "walk"); }
        void OnEvent(const Started<StrKey::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Stopped<StrKey::Shoot>& action) override { s_Heard.push_back("fire"); }
    };

    static_assert(std::is_same_v<StartedListener<StrKey::Shoot>, EventListener<Started<StrKey::Shoot>>>);
    static_assert(std::is_same_v<OngoingListener<StrKey::Shoot>, EventListener<Ongoing<StrKey::Shoot>>>);
    static_assert(std::is_same_v<TriggeredListener<StrKey::Shoot>, EventListener<Triggered<StrKey::Shoot>>>);
    static_assert(std::is_same_v<StoppedListener<StrKey::Shoot>, EventListener<Stopped<StrKey::Shoot>>>);
    static_assert(std::is_same_v<CanceledListener<StrKey::Shoot>, EventListener<Canceled<StrKey::Shoot>>>);

    using EveryMoment = EventListener<Started<StrKey::Shoot>, Ongoing<StrKey::Shoot>, Triggered<StrKey::Shoot>, Stopped<StrKey::Shoot>, Canceled<StrKey::Shoot>>;
    static_assert(std::is_base_of_v<EveryMoment, ActionListener<StrKey::Shoot>>);

    class Archer : public ScriptableEntity,
                   public StartedListener<StrKey::Shoot>,
                   public OngoingListener<StrKey::Shoot>,
                   public TriggeredListener<StrKey::Attack, StrKey::Shoot>,
                   public StoppedListener<StrKey::Shoot>,
                   public CanceledListener<StrKey::Shoot> {

        void OnEvent(const Started<StrKey::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Ongoing<StrKey::Shoot>& action) override { s_Heard.push_back("aim"); }
        void OnEvent(const Triggered<StrKey::Attack, StrKey::Shoot>& action) override { s_Heard.push_back(action.Is(StrKey::Attack) ? "swing" : "ready"); }
        void OnEvent(const Stopped<StrKey::Shoot>& action) override { s_Heard.push_back("fire"); }
        void OnEvent(const Canceled<StrKey::Shoot>& action) override { s_Heard.push_back("put away"); }
    };

    class Bow : public ScriptableEntity, public ActionListener<StrKey::Shoot>, public ActionListener<StrKey::Attack, StrKey::Move> {
        void OnEvent(const Started<StrKey::Shoot>& action) override { s_Heard.push_back("draw"); }
        void OnEvent(const Stopped<StrKey::Shoot>& action) override { s_Heard.push_back("fire"); }

        void OnEvent(const Triggered<StrKey::Attack, StrKey::Move>& action) override { s_Heard.push_back(action.Is(StrKey::Attack) ? "swing" : "walk"); }
    };

    class Sword : public ScriptableEntity {
        void OnCreate() override {
            Listen(StrKey::Attack, ActionMoment::Triggered, &Sword::Swing);
            Listen(StrKey::Attack, ActionMoment::Stopped, [](const ActionEvent& action) { s_Heard.push_back("rest " + std::to_string((int)action.HeldTime)); });
            Listen(&Sword::OnMove);
        }

        void Swing() { s_Heard.push_back("swing"); }
        void OnMove(const Canceled<StrKey::Move>& action) { s_Heard.push_back("stand"); }
    };

    struct Game {
        Game() {
            Ref<ActionSet> world = CreateRef<ActionSet>();
            world->Add({ StrKey::Move, ActionKind::Axis2D, { TestKeys::WASD } });
            world->Add({ StrKey::Attack, { KeyCode::Space } });
            world->Add({ StrKey::Shoot, { KeyCode::Q } });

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
            Listener listener = Events::Listen<Ongoing<StrKey::Attack>>([](const Ongoing<StrKey::Attack>& action) { s_Heard.push_back("hold"); });
            CHECK(game.Tap(KeyCode::Space) == Heard { "hold" });
        }
        CHECK(game.Tap(KeyCode::Space).empty());
    }
}
