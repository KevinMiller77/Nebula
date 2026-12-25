#include <doctest/doctest.h>

#include <functional>
#include <map>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Events/EventListener.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>
#include <Scene/RegisterTypes.h>
#include <Scene/Scenes.h>
#include <Storage/Storage.h>
#include <Utils/TextYAML.h>

using namespace Thane;

namespace {
    Str( Town     );
    Str( Forest   );
    Str( Clearing );
    Str( Gate     );
    Str( Cave     );
    Str( Den      );
    Str( Cellar   );
    Str( Camp     );

    Str( Hero     );
    Str( Wolf     );
    Str( Owl      );
    Str( Hat      );
    Str( Chest    );
    Str( Dog      );

    Str( Health   );
    Str( Follows  );
    Str( Target   );

    struct Health { int Now = 100; };
    struct Follows { Entity Target; };

    struct EWolf : Entity {
        explicit EWolf(Entity entity) : Entity(entity) {}
    };

    void SaveFollows(Entity entity, YAML::Node& data) {
        if (entity.GetComponent<Follows>().Target.IsValid())
            data[Str::Target] = entity.GetComponent<Follows>().Target.GetComponent<IdentityComponent>().ID.ToString();
    }

    void LoadFollows(Entity entity, const YAML::Node& data) {
        if (data[Str::Target])
            entity.GetComponent<Follows>().Target = entity.GetScene()->FindEntity(Thane::GUID::FromString(ReadText(data[Str::Target])));
    }

    void AddFamily(Scene& scene) {
        Entity hero = scene.CreateEntity(Str::Hero);
        hero.AddComponent<Health>().Now = 80;
        hero.AddComponent<PersistentComponent>(Str::Hero, Reach::EveryScene);

        Entity hat = scene.CreateEntity(Str::Hat);
        hat.AddComponent<PersistentComponent>();
        hat.SetParent(hero);

        Entity wolf = scene.CreateEntity<EWolf>(Str::Wolf), owl = scene.CreateEntity(Str::Owl);
        for (Entity pet : { wolf, owl }) {
            pet.AddComponent<Health>().Now = pet == wolf ? 30 : 12;
            pet.AddComponent<Follows>().Target = hero;
            pet.AddComponent<PersistentComponent>(pet.GetName(), Reach::EveryScene);
        }
    }

    void AddEntryPoint(Scene& scene, const std::string& name, float x, bool isDefault) {
        Entity point = scene.CreateEntity(name);
        point.AddComponent<EntryPointComponent>(isDefault);
        point.GetComponent<TransformComponent>().Translation.X = x;
    }

    void BuildClearing(Scene& scene) {
        AddEntryPoint(scene, Str::Gate, 5.0f, true);
        AddEntryPoint(scene, Str::Cave, 9.0f, false);
        scene.CreateEntity(Str::Dog).AddComponent<Health>();
    }

    void BuildDen(Scene& scene) {
        for (const char* name : { Str::Wolf, Str::Owl }) {
            Entity pet = scene.CreateEntity(name);
            pet.AddComponent<Health>().Now = 1;
            pet.AddComponent<PersistentComponent>(name, Reach::EveryScene, name == Str::Wolf ? Lifetime::Playthrough : Lifetime::Profile);
        }

        Entity chest = scene.CreateEntity(Str::Chest);
        chest.AddComponent<Health>();
        chest.AddComponent<PersistentComponent>();
    }

    void BuildCellar(Scene& scene) {
        Entity chest = scene.CreateEntity(Str::Chest);
        chest.AddComponent<Health>();
        chest.AddComponent<PersistentComponent>(Str::Chest);
    }

    void BuildCamp(Scene& scene) {
        AddFamily(scene);
        Entity hero = scene.FindPersistent(Str::Hero), hat = hero.GetComponent<ChildrenComponent>().Children.front();

        for (const auto& [name, target] : { std::pair("Camera", hero), std::pair("Lamp", hat) }) {
            Entity watcher = scene.CreateEntity(name);
            watcher.AddComponent<Follows>().Target = target;
            watcher.AddComponent<PersistentComponent>();
        }
    }

    struct Game : EventListener<SceneEntered> {
        Game() {
            ComponentTypes::RegisterEngineTypes();
            ComponentTypes::Register<Health>(Str::Health);
            ComponentTypes::Register<Follows>(Str::Follows, SaveFollows, LoadFollows);
            RegisterType<EWolf>(Str::Wolf);

            Scenes::Use({ { Str::Town, AddFamily }, { Str::Forest, [](Scene&) {} }, { Str::Clearing, BuildClearing }, { Str::Den, BuildDen }, { Str::Camp, BuildCamp }, { Str::Cellar, BuildCellar } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() {
            Scenes::Shutdown();
            Storage::Shutdown();
        }

        void OnEvent(const SceneEntered& entered) override {
            Arrived.clear();
            HeroX = Find(Str::Hero).GetComponent<TransformComponent>().Translation.X;
            for (Entity entity : entered.Arrived)
                Arrived.push_back(entity.GetName());
        }

        void GoTo(const std::string& scene, const std::string& entryPoint = "") {
            REQUIRE(Scenes::Switch(scene, { .EntryPoint = entryPoint }));
            Scenes::ApplySwitch();
        }

        static Entity Find(const std::string& name) { return Scenes::GetCurrent()->FindPersistent(name); }
        static float GetX(const std::string& name) { return Find(name).GetComponent<TransformComponent>().Translation.X; }
        static int GetHealth(const std::string& name) { return Find(name).GetComponent<Health>().Now; }
        static size_t CountEntities() { return Scenes::GetCurrent()->GetView<TransformComponent>().size(); }

        std::vector<std::string> Arrived;
        float HeroX = 0.0f;
    };

    using Names = std::vector<std::string>;
}

TEST_SUITE("Arriving entities") {
    TEST_CASE("A hero and two pets go through a switch, as the same entities") {
        Game game;
        CHECK(game.Arrived.empty());
        CHECK(Game::CountEntities() == 4);
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 25;
        Thane::GUID heroID = Game::Find(Str::Hero).GetComponent<IdentityComponent>().ID;

        for (const char* scene : { Str::Forest, Str::Town, Str::Town, Str::Forest }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl });
            CHECK(Game::CountEntities() == 4);
            CHECK(Game::GetHealth(Str::Hero) == 80);
            CHECK(Game::GetHealth(Str::Wolf) == 25);
            CHECK(Game::GetHealth(Str::Owl) == 12);

            Entity hero = Game::Find(Str::Hero);
            CHECK(hero.GetComponent<IdentityComponent>().ID == heroID);
            CHECK(hero.GetComponent<ChildrenComponent>().Children.size() == 1);
            CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == hero);
            CHECK(Game::Find(Str::Wolf).Is<EWolf>());
            CHECK(Game::Find(Str::Owl).GetComponent<Follows>().Target == hero);
        }
    }

    TEST_CASE("One that waits is found again, and nowhere else") {
        Game game;
        game.GoTo(Str::Forest);
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;

        game.GoTo(Str::Town);
        CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
        CHECK_FALSE(Game::Find(Str::Wolf));

        game.GoTo(Str::Forest);
        CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
        CHECK(Game::GetHealth(Str::Wolf) == 7);
        CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == Game::Find(Str::Hero));

        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::EveryScene;
        game.GoTo(Str::Town);
        CHECK(Game::GetHealth(Str::Wolf) == 7);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("One that waits where the scene builds it is found again there, and nowhere else") {
        Game game;
        Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Wolf).GetComponent<Health>().Now = 7;

        for (int visit = 0; visit < 2; visit++) {
            game.GoTo(Str::Den);
            CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
            CHECK_FALSE(Game::Find(Str::Wolf));

            game.GoTo(Str::Town);
            CHECK(game.Arrived == Names { Str::Hero, Str::Owl });
            CHECK(Game::GetHealth(Str::Wolf) == 7);
            CHECK(Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach == Reach::ThisScene);
        }

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Wolf));
        for (const char* scene : { Str::Den, Str::Town }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Wolf));
        }
    }

    TEST_CASE("A lifetime that the game changed counts on the next visit") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).GetComponent<PersistentComponent>().Lifetime = Lifetime::Run;
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;

        game.GoTo(Str::Town);
        game.GoTo(Str::Den);
        CHECK(Game::GetHealth(Str::Chest) == 1);
        CHECK(Game::Find(Str::Chest).GetComponent<PersistentComponent>().Lifetime == Lifetime::Run);

        game.GoTo(Str::Town);
        Storage::Reset(Lifetime::Run);
        game.GoTo(Str::Den);
        CHECK(Game::GetHealth(Str::Chest) == 100);
    }

    TEST_CASE("A scene that builds someone who came along doesn't get a second one") {
        for (bool isCarried : { false, true }) {
            CAPTURE(isCarried);
            Game game;
            if (isCarried)
                Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));

            game.GoTo(Str::Den);
            CHECK(Game::CountEntities() == 5);
            CHECK(Game::GetHealth(Str::Wolf) == 30);
            CHECK(Game::GetHealth(Str::Owl) == 12);
        }

        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find(Str::Owl));
    }

    TEST_CASE("What was carried and is put down stays there, and is built nowhere else") {
        Game game;
        Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
        Game::Find(Str::Owl).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Forest);
        Game::Find(Str::Owl).ClearParent();

        for (const char* scene : { Str::Town, Str::Den }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Owl));
        }

        game.GoTo(Str::Forest);
        CHECK(Game::Find(Str::Owl));
    }

    TEST_CASE("What the hero leaves behind is still there when the hero has moved on") {
        Game game;
        Game::Find(Str::Hat).ClearParent();
        Game::Find(Str::Hat).GetComponent<TransformComponent>().Translation.X = 3.0f;

        game.GoTo(Str::Forest);
        CHECK_FALSE(Game::Find(Str::Hat));
        game.GoTo(Str::Town);
        CHECK(Game::CountEntities() == 4);
        CHECK(Game::Find(Str::Hat).GetComponent<TransformComponent>().Translation.X == 3.0f);
        CHECK_FALSE(Game::Find(Str::Hat).GetParent());
    }

    TEST_CASE("What is carried or used up doesn't take away what has the same name in another scene") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));

        game.GoTo(Str::Cellar);
        CHECK(Game::CountEntities() == 6);
        CHECK(Game::GetHealth(Str::Chest) == 100);
        Entity carried = Game::Find("Chest1");
        CHECK(carried.GetParent() == Game::Find(Str::Hero));
        CHECK(carried.GetComponent<Health>().Now == 1);
        Scenes::GetCurrent()->RemoveEntity(carried);

        for (const char* scene : { Str::Den, Str::Cellar }) {
            game.GoTo(scene);
            CHECK(Game::Find(Str::Chest).IsValid() == (scene == Str::Cellar));
        }
    }

    TEST_CASE("One that got a number in one scene has its own name again in the next") {
        Game game;
        game.GoTo(Str::Den);
        Game::Find(Str::Chest).SetParent(Game::Find(Str::Hero));
        game.GoTo(Str::Cellar);
        REQUIRE(Game::Find("Chest1"));

        for (const char* scene : { Str::Forest, Str::Cellar, Str::Den }) {
            game.GoTo(scene);
            CHECK(Game::Find("Chest1").IsValid() == (scene == Str::Cellar));
            CHECK(Game::Find(Str::Chest).IsValid());
        }
    }

    TEST_CASE("Only the scene that builds something notes that it is gone, and what was made leaves no note") {
        Game game;
        game.GoTo(Str::Den);
        Entity hero = Game::Find(Str::Hero), potion = Scenes::GetCurrent()->CreateEntity("Potion");
        potion.AddComponent<PersistentComponent>();
        potion.SetParent(hero);
        Game::Find(Str::Chest).SetParent(hero);

        game.GoTo(Str::Forest);
        for (const char* used : { "Potion", Str::Chest })
            Scenes::GetCurrent()->RemoveEntity(Game::Find(used));

        game.GoTo(Str::Town);
        CHECK_FALSE(Storage::Get(Lifetime::Playthrough).Save()["Removed"]);
        CHECK_FALSE(Storage::GetForScene(Str::Forest, Lifetime::Playthrough).Save()["Removed"]);
        CHECK(Storage::GetForScene(Str::Den, Lifetime::Playthrough).Save()["Removed"].size() == 1);
        game.GoTo(Str::Den);
        CHECK_FALSE(Game::Find(Str::Chest));
    }

    TEST_CASE("One that joins during play is there once when it comes home") {
        Game game;
        game.GoTo(Str::Clearing);
        for (entt::entity handle : Scenes::GetCurrent()->GetView<Health>()) {
            if (Entity entity(handle, Scenes::GetCurrent()); entity.GetName() == Str::Dog)
                entity.AddComponent<PersistentComponent>(Str::Dog, Reach::EveryScene);
        }

        for (const char* scene : { Str::Forest, Str::Clearing, Str::Forest }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf, Str::Owl, Str::Dog });
            CHECK(Game::CountEntities() == (scene == Str::Forest ? 5 : 7));
        }

        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Dog));
        game.GoTo(Str::Clearing);
        CHECK(Game::CountEntities() == 6);
    }

    TEST_CASE("One that died can be made again on entry") {
        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (entered.Scene.FindPersistent(Str::Owl))
                return;

            Entity owl = entered.Scene.CreateEntity(Str::Owl);
            owl.AddComponent<Health>().Now = 50;
            owl.AddComponent<PersistentComponent>(Str::Owl, Reach::EveryScene);
        });

        for (const char* scene : { Str::Den, Str::Forest, Str::Town }) {
            game.GoTo(scene);
            REQUIRE(Game::Find(Str::Owl));
            CHECK(Game::GetHealth(Str::Owl) == (scene == Str::Den ? 50 : 49));
            Game::Find(Str::Owl).GetComponent<Health>().Now = 49;
        }

        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("One that waits in another scene isn't made a second time on entry") {
        for (bool isCarried : { false, true }) {
            CAPTURE(isCarried);
            Game game;
            game.GoTo(Str::Forest);
            Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
            if (isCarried) {
                Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));
                Game::Find(Str::Wolf).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;
            }

            Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
                if (!entered.Scene.FindPersistent(Str::Owl))
                    entered.Scene.CreateEntity(Str::Owl).AddComponent<PersistentComponent>(Str::Owl, Reach::EveryScene);
            });

            game.GoTo(Str::Cellar);
            CHECK_FALSE(Game::Find(Str::Owl));
            game.GoTo(Str::Forest);
            CHECK(Game::GetHealth(Str::Owl) == 12);

            Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));
            game.GoTo(Str::Cellar);
            CHECK(Game::Find(Str::Owl));
        }
    }

    TEST_CASE("What is made on entry isn't made again once it was carried away, used up or joined") {
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (Scenes::GetCurrentName() == Str::Clearing)
                entered.Scene.CreateEntity("Key").AddComponent<Health>();
        });

        for (bool isJoining : { false, true }) {
            for (bool isUsedUp : { false, true }) {
                CAPTURE(isJoining);
                CAPTURE(isUsedUp);
                Game game;
                game.GoTo(Str::Clearing);
                const size_t count = Game::CountEntities();
                auto findKey = [] {
                    for (entt::entity handle : Scenes::GetCurrent()->GetView<Health>()) {
                        if (Entity entity(handle, Scenes::GetCurrent()); entity.GetName() == "Key")
                            return entity;
                    }

                    return Entity();
                };

                findKey().AddComponent<PersistentComponent>("", isJoining ? Reach::EveryScene : Reach::ThisScene);
                if (!isJoining)
                    findKey().SetParent(Game::Find(Str::Hero));

                game.GoTo(Str::Forest);
                REQUIRE(findKey());
                if (isUsedUp)
                    Scenes::GetCurrent()->RemoveEntity(findKey());
                else if (!isJoining)
                    findKey().ClearParent();

                game.GoTo(Str::Clearing);
                CHECK(Game::CountEntities() == (isJoining && !isUsedUp ? count : count - 1));
            }
        }
    }

    TEST_CASE("Those that come along keep their names, and what is there gets a number") {
        Game game;
        game.GoTo(Str::Forest);
        Entity other = Scenes::GetCurrent()->CreateEntity("OtherWolf");
        other.AddComponent<Health>().Now = 1;
        other.AddComponent<PersistentComponent>("Sword");

        game.GoTo(Str::Town);
        Entity sword = Scenes::GetCurrent()->CreateEntity("Sword");
        sword.AddComponent<Health>().Now = 2;
        sword.AddComponent<PersistentComponent>("Sword", Reach::EveryScene);

        game.GoTo(Str::Forest);
        CHECK(Game::GetHealth("Sword") == 2);
        CHECK(Game::GetHealth("Sword1") == 1);
    }

    TEST_CASE("Resetting only what goes from scene to scene builds it again") {
        Game game;
        game.GoTo(Str::Forest);
        Storage::Get(Lifetime::Playthrough).Reset();
        game.GoTo(Str::Town);
        CHECK(Game::CountEntities() == 4);
        CHECK(Game::GetHealth(Str::Hero) == 80);
    }

    TEST_CASE("What the scene builds still links to those that come back") {
        Game game;
        for (const char* scene : { Str::Camp, Str::Forest, Str::Camp }) {
            game.GoTo(scene);
            CHECK(Game::CountEntities() == (scene == Str::Forest ? 4 : 6));
            CHECK(Game::GetHealth(Str::Wolf) == 30);
            if (scene == Str::Forest)
                continue;

            CHECK(Game::Find("Camera").GetComponent<Follows>().Target == Game::Find(Str::Hero));
            CHECK(Game::Find("Lamp").GetComponent<Follows>().Target == Game::Find(Str::Hat));
            CHECK(Game::Find(Str::Hat).GetParent() == Game::Find(Str::Hero));
        }

        CHECK_FALSE(Storage::GetForScene(Str::Camp, Lifetime::Playthrough).Save()["Changed"]);
    }

    TEST_CASE("Without its component, nothing is kept about it any more") {
        Game game;
        for (int visit = 0; visit < 3; visit++) {
            game.GoTo(Str::Den);
            CHECK(Game::GetHealth(Str::Chest) == (visit == 1 ? 1 : 100));
            Game::Find(Str::Chest).GetComponent<Health>().Now = 1;
            if (visit == 1)
                Game::Find(Str::Chest).RemoveComponent<PersistentComponent>();
            game.GoTo(Str::Town);
        }
    }

    TEST_CASE("One that is gone is gone in every scene, until a new playthrough") {
        Game game;
        game.GoTo(Str::Forest);
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Owl));

        for (const char* scene : { Str::Town, Str::Forest, Str::Town }) {
            game.GoTo(scene);
            CHECK_FALSE(Game::Find(Str::Owl));
            CHECK(Game::Find(Str::Wolf));
        }

        Storage::Reset(Lifetime::Playthrough);
        game.GoTo(Str::Town);
        CHECK(game.Arrived.empty());
        CHECK(Game::GetHealth(Str::Owl) == 12);
        CHECK(Game::CountEntities() == 4);
    }

    TEST_CASE("A child can come along alone, from where it stood in the world") {
        Game game;
        Entity cart = Scenes::GetCurrent()->CreateEntity("Cart");
        cart.GetComponent<TransformComponent>().Translation.X = 10.0f;
        Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X = 2.0f;
        Game::Find(Str::Wolf).SetParent(cart);

        game.GoTo(Str::Forest);
        CHECK_FALSE(Game::Find(Str::Wolf).GetParent());
        CHECK(Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X == 12.0f);
    }

    TEST_CASE("A child comes along without its parent, also when that one is kept in its scene") {
        for (bool isMade : { true, false }) {
            CAPTURE(isMade);
            Game game;
            game.GoTo(Str::Den);
            Entity cart = isMade ? Scenes::GetCurrent()->CreateEntity("Cart") : Game::Find(Str::Chest);
            if (isMade)
                cart.AddComponent<PersistentComponent>();
            else
                cart.SetParent(Scenes::GetCurrent()->CreateEntity("Raft"));
            Game::Find(Str::Hero).SetParent(cart);

            game.GoTo(Str::Forest);
            CHECK(game.Arrived.size() == 3);
            CHECK(Game::Find(Str::Hero));

            game.GoTo(Str::Den);
            CHECK(Game::CountEntities() == (isMade ? 6 : 5));
            CHECK_FALSE(Game::Find(Str::Hero).GetParent());
        }
    }

    TEST_CASE("Those that arrive stand at the entry point before the game hears of it") {
        Game game;
        Game::Find(Str::Wolf).GetComponent<TransformComponent>().Translation.X = 2.0f;

        game.GoTo(Str::Clearing, Str::Cave);
        CHECK(game.HeroX == 9.0f);
        CHECK(Game::GetX(Str::Wolf) == 9.0f);

        game.GoTo(Str::Clearing);
        CHECK(game.HeroX == 5.0f);

        game.GoTo(Str::Forest);
        CHECK(game.HeroX == 5.0f);
    }

    TEST_CASE("A game can place those that arrive itself") {
        Game game;
        Scenes::SetPlacesArrivals(false);

        game.GoTo(Str::Clearing, Str::Cave);
        CHECK(game.HeroX == 0.0f);
    }

    TEST_CASE("What a pet carries comes with it, whatever it says itself") {
        Game game;
        Game::Find(Str::Owl).SetParent(Game::Find(Str::Wolf));
        Game::Find(Str::Owl).GetComponent<PersistentComponent>().Reach = Reach::ThisScene;

        for (const char* scene : { Str::Forest, Str::Town }) {
            game.GoTo(scene);
            CHECK(game.Arrived == Names { Str::Hero, Str::Wolf });
            CHECK(Game::Find(Str::Owl).GetParent() == Game::Find(Str::Wolf));
            CHECK(Game::CountEntities() == 4);
        }
    }

    TEST_CASE("Those that come along are written as YAML and read back") {
        Game game;
        game.GoTo(Str::Forest);
        Storage& storage = Storage::Get(Lifetime::Playthrough);
        YAML::Node saved = YAML::Load(YAML::Dump(storage.Save()));
        CHECK(saved["Added"].size() == 3);

        Game::Find(Str::Hero).GetComponent<Health>().Now = 1;
        REQUIRE(storage.Load(saved));
        game.GoTo(Str::Town);
        CHECK(Game::GetHealth(Str::Hero) == 80);
        CHECK(Game::Find(Str::Wolf).GetComponent<Follows>().Target == Game::Find(Str::Hero));
    }
}
