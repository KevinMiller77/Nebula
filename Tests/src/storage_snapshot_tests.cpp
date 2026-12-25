#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Events/EventListener.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>
#include <Scene/FadeTransition.h>
#include <Scene/Scenes.h>
#include <Storage/StorageSnapshot.h>
#include <Utils/Random.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Str( Track  );
    Str( Garage );

    Str( Car    );
    Str( Cone   );
    Str( Pit    );
    Str( Bag    );
    Str( Coin   );
    Str( Chest  );

    Str( Points );
    Str( Laps   );

    void BuildTrack(Scene& scene) {
        scene.CreateEntity(Str::Car).AddComponent<PersistentComponent>(Str::Car, Reach::EveryScene);
        scene.CreateEntity(Str::Cone).AddComponent<PersistentComponent>(Str::Cone);
    }

    class ChangesPointsAtTheEnd : public NativeScript {
    protected:
        void OnDestroy() override { Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Points, 98); }
    };

    struct Game : EventListener<SceneEntered, SceneLeaving> {
        explicit Game(const std::function<void(Scene&)>& onEntered = nullptr) : OnEntered(onEntered) {
            ComponentTypes::RegisterEngineTypes();
            Scenes::Use({ { Str::Track, BuildTrack }, { Str::Garage, [](Scene&) {} } }, Scenes::GetID(Str::Track));
            Scenes::Start();
        }

        ~Game() {
            Scenes::Shutdown();
            Storage::Shutdown();
        }

        void OnEvent(const SceneEntered& entered) override {
            if (OnEntered)
                OnEntered(entered.Scene);
        }

        void OnEvent(const SceneLeaving& leaving) override {
            if (OnLeaving)
                OnLeaving();
        }

        static void ApplySwitch(bool isTaken) {
            REQUIRE(isTaken);
            Scenes::ApplySwitch();
        }

        static void GoTo(const std::string& scene) { ApplySwitch(Scenes::Switch(scene)); }

        static Entity Find(const std::string& name) { return Scenes::GetCurrent()->FindPersistent(name); }
        static float& GetPlace(const std::string& name) { return Find(name).GetComponent<TransformComponent>().Translation.X; }
        static Variables& GetValues() { return Storage::Get(Lifetime::Playthrough).GetValues(); }

        static int Count(const std::string& name) {
            int count = 0;
            for (entt::entity handle : Scenes::GetCurrent()->GetView<IdentityComponent>())
                count += Entity(handle, Scenes::GetCurrent()).GetName() == name;

            return count;
        }

        std::function<void(Scene&)> OnEntered;
        std::function<void()> OnLeaving;
    };

    StorageSnapshot WriteAndRead(const StorageSnapshot& snapshot) { return *StorageSnapshot::Load(YAML::Load(YAML::Dump(snapshot.Save()))); }
}

TEST_SUITE("StorageSnapshot") {
    TEST_CASE("A checkpoint goes back, as often as wanted, also from a file") {
        Game game;
        Game::GoTo(Str::Garage);
        Game::ApplySwitch(Scenes::Switch(Str::Track, { .EntryPoint = Str::Pit, .Values = { { Str::Laps, 3 } } }));
        Game::GetValues().Set(Str::Points, 10);
        Game::GetPlace(Str::Car) = 1.0f;
        Game::GetPlace(Str::Cone) = 2.0f;
        StorageSnapshot checkpoint = Storage::TakeSnapshot(Lifetime::Playthrough);

        bool isInTheGarage = false;
        for (const StorageSnapshot& snapshot : { checkpoint, checkpoint, WriteAndRead(checkpoint) }) {
            Game::GetValues().Set(Str::Points, 99);
            Game::GetPlace(Str::Car) = 50.0f;
            Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Cone));
            if (isInTheGarage)
                Game::GoTo(Str::Garage);
            isInTheGarage = true;

            Game::ApplySwitch(Scenes::SwitchToSnapshot(snapshot));
            CHECK(Scenes::GetCurrentName() == Str::Track);
            CHECK(Scenes::GetEntry().Reason == EntryReason::Load);
            CHECK(Scenes::GetEntry().From == Str::Garage);
            CHECK(Scenes::GetEntry().EntryPoint == Str::Pit);
            CHECK(Scenes::GetEntry().Values.Get(Str::Laps, 0) == 3);

            CHECK(Game::GetValues().Get(Str::Points, 0) == 10);
            CHECK(Game::GetPlace(Str::Car) == 1.0f);
            CHECK(Game::GetPlace(Str::Cone) == 2.0f);
        }

        CHECK(YAML::Dump(WriteAndRead(checkpoint).Save()) == YAML::Dump(checkpoint.Save()));
    }

    TEST_CASE("A level starts over as it was on arrival, and the scenes before it too") {
        Game game;
        Game::GetPlace(Str::Cone) = 2.0f;
        Game::GoTo(Str::Garage);
        Game::GetValues().Set(Str::Points, 10);
        StorageSnapshot arrival = Storage::TakeSnapshot(Lifetime::Playthrough);

        Game::GetValues().Set(Str::Points, 99);
        Game::GetPlace(Str::Car) = 50.0f;
        Game::GoTo(Str::Track);
        Game::GetPlace(Str::Cone) = 7.0f;
        Game::GoTo(Str::Garage);

        Storage::Restore(arrival);
        Game::ApplySwitch(Scenes::Reload());
        CHECK(Game::GetValues().Get(Str::Points, 0) == 10);
        CHECK(Game::GetPlace(Str::Car) == 0.0f);

        Game::GoTo(Str::Track);
        CHECK(Game::GetPlace(Str::Cone) == 2.0f);
    }

    TEST_CASE("A snapshot can be taken in SceneEntered, also of what was just made there") {
        std::vector<StorageSnapshot> arrivals;
        Game game([&](Scene& scene) {
            if (Scenes::GetCurrentName() != Str::Track)
                return;

            scene.CreateEntity(Str::Coin).AddComponent<PersistentComponent>(Str::Coin);
            scene.CreateEntity(Str::Chest).AddComponent<PersistentComponent>();
            arrivals.push_back(Storage::TakeSnapshot(Lifetime::Playthrough));
        });

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Coin));
        Game::GetPlace(Str::Chest) = 3.0f;
        for (int visit = 0; visit < 2; visit++) {
            Game::GoTo(Str::Garage);
            Game::GoTo(Str::Track);
            CHECK(Game::Count(Str::Coin) == 0);
            CHECK(Game::GetPlace(Str::Chest) == 3.0f);
        }

        const StorageSnapshot first = arrivals.front(), last = arrivals.back();
        Game::ApplySwitch(Scenes::SwitchToSnapshot(last));
        CHECK(Game::Count(Str::Coin) == 0);
        CHECK(Game::GetPlace(Str::Chest) == 3.0f);

        Game::ApplySwitch(Scenes::SwitchToSnapshot(first));
        CHECK(Game::Count(Str::Coin) == 1);
        CHECK(Game::GetPlace(Str::Chest) == 0.0f);
    }

    TEST_CASE("Playing on after a snapshot stores what is there at the end, once") {
        Game game;
        Entity bag = Scenes::GetCurrent()->CreateEntity(Str::Bag);
        bag.AddComponent<PersistentComponent>(Str::Bag);
        Game::Find(Str::Cone).SetParent(bag);
        Storage::TakeSnapshot(Lifetime::Playthrough);

        Game::Find(Str::Cone).ClearParent();
        Game::GetPlace(Str::Cone) = 4.0f;
        Game::GoTo(Str::Garage);
        Game::GoTo(Str::Track);
        CHECK(Game::Count(Str::Cone) == 1);
        CHECK(Game::Count(Str::Bag) == 1);
        CHECK(Game::GetPlace(Str::Cone) == 4.0f);
    }

    TEST_CASE("One that got a number still has it after a snapshot, and its own name elsewhere") {
        Game game;
        Game::GoTo(Str::Garage);
        Scenes::GetCurrent()->CreateEntity(Str::Cone).AddComponent<PersistentComponent>(Str::Cone).Reach = Reach::EveryScene;
        Game::Find(Str::Cone).SetParent(Game::Find(Str::Car));
        Game::GoTo(Str::Track);
        REQUIRE(Game::Find("Cone1"));

        for (int i = 0; i < 2; i++) {
            Storage::TakeSnapshot(Lifetime::Playthrough);
            CHECK(Game::Find("Cone1"));
            CHECK(Game::Find(Str::Cone));
        }

        Game::GoTo(Str::Garage);
        CHECK(Game::Find(Str::Cone));
        CHECK_FALSE(Game::Find("Cone1"));
    }

    TEST_CASE("Going back to before a scene was entered makes it fresh, and leaves the other lifetimes alone") {
        Game game;
        StorageSnapshot start = Storage::TakeSnapshot(Lifetime::Playthrough);
        Game::GoTo(Str::Garage);
        Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
        Scenes::GetCurrent()->CreateEntity("Tool").AddComponent<PersistentComponent>("Tool");
        Storage::Get(Lifetime::Profile).GetValues().Set(Str::Points, 5);
        Game::GoTo(Str::Track);

        Storage::Restore(start);
        Game::GoTo(Str::Garage);
        CHECK_FALSE(Scenes::GetCurrent()->FindPersistent("Tool"));
        CHECK(Storage::Get(Lifetime::Profile).GetValues().Get(Str::Points, 0) == 5);
    }

    TEST_CASE("Switching to a snapshot gives it back when the scenes are swapped, so the old scene can't change it") {
        Game game;
        Game::GetValues().Set(Str::Points, 10);
        Game::GetPlace(Str::Cone) = 2.0f;
        StorageSnapshot checkpoint = Storage::TakeSnapshot(Lifetime::Playthrough);

        Game::GoTo(Str::Garage);
        Scenes::GetCurrent()->CreateEntity().AddComponent<NativeScriptComponent>().Bind<ChangesPointsAtTheEnd>();
        Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
        auto fade = CreateRef<FadeTransition>();
        fade->OutSeconds = fade->InSeconds = 1.0f;
        Game::ApplySwitch(Scenes::SwitchToSnapshot(checkpoint, fade));
        CHECK(Scenes::IsSwitching());
        CHECK(Scenes::GetCurrentName() == Str::Garage);

        Game::GetValues().Set(Str::Points, 99);
        game.OnLeaving = [] { Game::GetValues().Set(Str::Points, 97); };

        Scenes::OnUpdate(1.0f);
        Scenes::ApplySwitch();
        CHECK(Scenes::GetCurrentName() == Str::Track);
        CHECK(Scenes::GetEntry().Reason == EntryReason::Load);
        CHECK(Game::GetValues().Get(Str::Points, 0) == 10);
        CHECK(Game::GetPlace(Str::Cone) == 2.0f);

        Scenes::OnUpdate(1.0f);
        Scenes::ApplySwitch();
        CHECK_FALSE(Scenes::IsSwitching());
    }

    TEST_CASE("Going back rolls new dice, not the same ones again") {
        Game game;
        StorageSnapshot snapshot = Storage::TakeSnapshot(Lifetime::Playthrough);

        Random::Seed(7);
        RandomGenerator dice(7);
        CHECK(Random::UInt() == dice.UInt());

        Storage::Restore(WriteAndRead(snapshot));
        CHECK(Random::UInt() == dice.UInt());

        Game::ApplySwitch(Scenes::SwitchToSnapshot(snapshot));
        CHECK(Random::UInt() == dice.UInt());
    }

    TEST_CASE("With a snapshot that is broken or has no scene, nothing changes") {
        Game game;
        Game::GetValues().Set(Str::Points, 10);
        Game::GetPlace(Str::Cone) = 2.0f;

        ErrorLog log;
        CHECK_FALSE(Scenes::SwitchToSnapshot(Storage::TakeSnapshot(Lifetime::Profile)));
        CHECK(log.Errors.size() == 1);

        const std::string good = "Storage: Playthrough\n";
        CHECK(StorageSnapshot::Load(YAML::Load(good)));
        for (const std::string& broken : { std::string("words"), std::string("Values: {}"), std::string("Storage: Yesterday"), good + "Scenes: [1]", good + "Scenes: {Track: 5}", good + "Scenes: {Track: {Values: 5}}", good + "Entry: 5", good + "Added: 5" }) {
            CAPTURE(broken);
            CHECK_FALSE(StorageSnapshot::Load(YAML::Load(broken)));
        }

        CHECK_FALSE(Scenes::SwitchToSnapshot(*StorageSnapshot::Load(YAML::Load(good + "Entry: {Scene: Moon}"))));

        Scenes::ApplySwitch();
        CHECK_FALSE(Scenes::IsSwitching());
        CHECK(Scenes::GetCurrentName() == Str::Track);
        CHECK(Game::GetValues().Get(Str::Points, 0) == 10);
        CHECK(Game::GetPlace(Str::Cone) == 2.0f);
    }
}
