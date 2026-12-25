#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>
#include <Scene/Scenes.h>
#include <Storage/Storage.h>
#include <Utils/TextYAML.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Temple  );
    Str( Town    );

    Str( KeyDoor );
    Str( Wall    );
    Str( Coin    );
    Str( Jeremy  );
    Str( Plain   );

    Str( Door    );
    Str( IsOpen  );
    Str( Paint   );
    Str( Opener  );
    Str( GaveItem );

    struct Door {
        bool IsOpen = false;
        std::string Paint = "red";
        Entity Opener;
    };

    struct Unregistered { int Number = 0; };

    void SaveDoor(Entity entity, YAML::Node& data) {
        const Door& door = entity.GetComponent<Door>();
        data[Str::IsOpen] = door.IsOpen;
        data[Str::Paint] = door.Paint;
        if (door.Opener.IsValid())
            data[Str::Opener] = door.Opener.GetComponent<IdentityComponent>().ID.ToString();
    }

    void LoadDoor(Entity entity, const YAML::Node& data) {
        Door& door = entity.GetComponent<Door>();
        door.IsOpen = data[Str::IsOpen].as<bool>();
        door.Paint = data[Str::Paint].as<std::string>();
        if (data[Str::Opener])
            door.Opener = entity.GetScene()->FindEntity(Thane::GUID::FromString(ReadText(data[Str::Opener])));
    }

    std::string s_DoorPaint;
    std::function<void(Scene&)> s_AddMore;
    std::vector<bool> s_SeenByScript;

    class DoorScript : public NativeScript {
    protected:
        void OnCreate() override { s_SeenByScript.push_back(GetComponent<Door>().IsOpen); }
    };

    void BuildTemple(Scene& scene) {
        Entity door = scene.CreateEntity(Str::KeyDoor);
        door.AddComponent<Door>().Paint = s_DoorPaint;
        door.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f), "", Str::Wall });
        door.AddComponent<NativeScriptComponent>().Bind<DoorScript>();
        door.AddComponent<PersistentComponent>(Str::KeyDoor);

        scene.CreateEntity(Str::Coin).AddComponent<PersistentComponent>(Str::Coin);
        scene.CreateEntity(Str::Jeremy).AddComponent<PersistentComponent>(Str::Jeremy).ForgetComponents();
        scene.CreateEntity(Str::Plain);

        if (s_AddMore)
            s_AddMore(scene);
    }

    struct Game {
        Game() {
            ComponentTypes::RegisterEngineTypes();
            ComponentTypes::Register<Door>(Str::Door, SaveDoor, LoadDoor);

            s_DoorPaint = "red";
            s_SeenByScript.clear();
            Scenes::Use({ { Str::Temple, BuildTemple }, { Str::Town, [](Scene&) {} } }, Scenes::GetID(Str::Temple));
            Scenes::Start();
        }

        ~Game() {
            Scenes::Shutdown();
            Storage::Shutdown();
            s_AddMore = nullptr;
        }

        static void GoTo(const std::string& scene) {
            REQUIRE(Scenes::Switch(scene));
            Scenes::ApplySwitch();
        }

        static void LeaveAndReturn() {
            GoTo(Str::Town);
            for (Lifetime lifetime : { Lifetime::Run, Lifetime::Playthrough, Lifetime::Profile }) {
                Storage& storage = Storage::GetForScene(Str::Temple, lifetime);
                REQUIRE(storage.Load(YAML::Load(YAML::Dump(storage.Save()))));
            }
            GoTo(Str::Temple);
        }

        static Entity Find(const std::string& name) {
            for (entt::entity handle : Scenes::GetCurrent()->GetView<TransformComponent>()) {
                Entity entity(handle, Scenes::GetCurrent());
                if (entity.GetName() == name)
                    return entity;
            }

            return {};
        }

        static YAML::Node Stored(Lifetime lifetime = Lifetime::Playthrough) { return Storage::GetForScene(Str::Temple, lifetime).Save(); }
    };
}

TEST_SUITE("Remembered entities") {
    TEST_CASE("An opened door is open on every later visit, before its script starts") {
        Game game;
        Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen = true;
        Game::Find(Str::KeyDoor).GetComponent<ColliderComponent2D>().SetEnabled(Str::Wall, false);
        Game::LeaveAndReturn();
        Game::LeaveAndReturn();

        Entity door = Game::Find(Str::KeyDoor);
        CHECK(door.GetComponent<Door>().IsOpen);
        CHECK(door.GetComponent<ColliderComponent2D>().GetColliders().size() == 1);
        CHECK_FALSE(door.GetComponent<ColliderComponent2D>().Find(Str::Wall)->Enabled);
        CHECK(s_SeenByScript == std::vector<bool> { false, true, true });
    }

    TEST_CASE("Only what changed is stored, so a new version of the scene is seen") {
        Game game;
        Game::Find(Str::Plain).GetComponent<TransformComponent>().Translation.X = 5.0f;
        Game::LeaveAndReturn();
        CHECK(Game::Stored().size() == 0);
        CHECK(Game::Find(Str::Plain).GetComponent<TransformComponent>().Translation.X == 0.0f);

        Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen = true;
        Game::GoTo(Str::Town);
        CHECK(Game::Stored()["Changed"][Str::KeyDoor]["Components"].size() == 1);
        CHECK(Game::Stored()["Changed"][Str::KeyDoor]["Components"][Str::Door].size() == 1);

        s_DoorPaint = "blue";
        Game::GoTo(Str::Temple);
        CHECK(Game::Find(Str::KeyDoor).GetComponent<Door>().Paint == "blue");
        CHECK(Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen);
    }

    TEST_CASE("A taken coin stays gone, with its children") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Shine").SetParent(Game::Find(Str::Coin)); };
        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Coin));
        Game::LeaveAndReturn();
        Game::LeaveAndReturn();
        CHECK_FALSE(Game::Find(Str::Coin));
        CHECK_FALSE(Game::Find("Shine"));
    }

    TEST_CASE("Jeremy gives his item once, and stands where he always stands") {
        Game game;
        Entity jeremy = Game::Find(Str::Jeremy);
        jeremy.GetComponent<PersistentComponent>().GetValues().Set(Str::GaveItem, true);
        jeremy.GetComponent<TransformComponent>().Translation.X = 5.0f;
        Game::LeaveAndReturn();

        jeremy = Game::Find(Str::Jeremy);
        CHECK(jeremy.GetComponent<PersistentComponent>().GetValues().Get(Str::GaveItem, false));
        CHECK(jeremy.GetComponent<TransformComponent>().Translation.X == 0.0f);
    }

    TEST_CASE("Components that were added or removed, and links, come back too") {
        Game game;
        Entity door = Game::Find(Str::KeyDoor), coin = Game::Find(Str::Coin);
        door.GetComponent<Door>().Opener = coin;
        door.RemoveComponent<ColliderComponent2D>();
        coin.AddComponent<TextComponent>("Shiny");
        Game::LeaveAndReturn();

        door = Game::Find(Str::KeyDoor);
        CHECK(door.GetComponent<Door>().Opener == Game::Find(Str::Coin));
        CHECK_FALSE(door.HasComponent<ColliderComponent2D>());
        REQUIRE(Game::Find(Str::Coin).HasComponent<TextComponent>());
        CHECK(Game::Find(Str::Coin).GetComponent<TextComponent>().Text == "Shiny");

        door.GetComponent<Door>().Opener = {};
        Game::LeaveAndReturn();
        CHECK_FALSE(Game::Find(Str::KeyDoor).GetComponent<Door>().Opener);
    }

    TEST_CASE("A scene stores nothing in what was reset while it was on") {
        Game game;
        Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen = true;
        Storage::Reset(Lifetime::Playthrough);
        Game::LeaveAndReturn();
        CHECK_FALSE(Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen);

        Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen = true;
        Storage::Reset(Lifetime::Run);
        Game::LeaveAndReturn();
        CHECK(Game::Find(Str::KeyDoor).GetComponent<Door>().IsOpen);
    }

    TEST_CASE("Each lifetime is stored in its own place") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Record").AddComponent<PersistentComponent>("Record").Lifetime = Lifetime::Profile; };
        Game game;
        Game::Find("Record").GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::GoTo(Str::Town);
        CHECK(Game::Stored().size() == 0);
        CHECK(Game::Stored(Lifetime::Profile)["Changed"].size() == 1);
    }

    TEST_CASE("Broken and unknown data doesn't stop the rest") {
        Game game;
        Game::GoTo(Str::Town);
        Storage& storage = Storage::GetForScene(Str::Temple, Lifetime::Playthrough);
        REQUIRE(storage.Load(YAML::Load("Changed: { KeyDoor: { Components: { Door: { IsOpen: maybe, Paint: green }, Magic: { Power: 3 } }, RemovedComponents: [Curse] }, Coin: 7, Later: { Values: { A: 1 } } }")));

        ErrorLog log;
        Game::GoTo(Str::Temple);
        CHECK(Game::Find(Str::KeyDoor).GetComponent<Door>().Paint == "red");
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Door of KeyDoor is broken") != std::string::npos);
        CHECK(log.Errors[1].find("Coin is broken") != std::string::npos);

        Game::GoTo(Str::Town);
        CHECK(Game::Stored()["Changed"][Str::KeyDoor]["Components"]["Magic"]["Power"].as<int>() == 3);
        CHECK(Game::Stored()["Changed"][Str::KeyDoor]["RemovedComponents"][0].as<std::string>() == "Curse");
        CHECK(Game::Stored()["Changed"]["Later"]["Values"]["A"].as<int>() == 1);
    }

    TEST_CASE("Without a name of its own, it is kept by the entity's name") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Chest").AddComponent<PersistentComponent>(); };
        Game game;
        Game::Find("Chest").GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::LeaveAndReturn();
        CHECK(Game::Find("Chest").GetComponent<TransformComponent>().Translation.X == 3.0f);
    }

    TEST_CASE("Names that are missing or taken are errors") {
        s_AddMore = [](Scene& scene) {
            scene.CreateEntity();
            scene.CreateEntity().AddComponent<PersistentComponent>();
            scene.CreateEntity("Copy").AddComponent<PersistentComponent>(Str::Coin);
        };

        ErrorLog log;
        Game game;
        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("Entity1 in Temple needs a name") != std::string::npos);
        CHECK(log.Errors[1].find("Coin and Copy in Temple are both kept as Coin") != std::string::npos);

        Game::Find("Copy").GetComponent<TransformComponent>().Translation.X = 5.0f;
        Game::LeaveAndReturn();
        CHECK(Game::Find(Str::Coin).GetComponent<TransformComponent>().Translation.X == 0.0f);
        CHECK(Game::Find("Copy").GetComponent<TransformComponent>().Translation.X == 0.0f);
    }

    TEST_CASE("A component that isn't registered is a warning, unless it is forgotten") {
        s_AddMore = [](Scene& scene) {
            Entity lost = scene.CreateEntity("Lost"), forgotten = scene.CreateEntity("Forgotten");
            for (Entity entity : { lost, forgotten })
                entity.AddComponent<Unregistered>();

            lost.AddComponent<PersistentComponent>("Lost");
            forgotten.AddComponent<PersistentComponent>("Forgotten").Forget<Unregistered>();
        };

        WarningLog log;
        Game game;
        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Lost") != std::string::npos);
    }
}
