#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>
#include <Scene/SceneAsset.h>
#include <Scene/Scenes.h>
#include <Storage/Storage.h>
#include <Utils/TextYAML.h>

#include "error_log.h"
#include "temp_folder.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Temple  );
    Str( Town    );
    Str( Cave    );

    Str( KeyDoor );
    Str( Wall    );
    Str( Coin    );
    Str( Key     );
    Str( Jeremy  );
    Str( Plain   );

    Str( Door    );
    Str( IsOpen  );
    Str( Paint   );
    Str( Opener  );
    Str( GaveItem );

    constexpr float s_QuarterTurn = 1.5707964f;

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

        static std::map<Thane::GUID, std::string> FindNamesByID() {
            std::map<Thane::GUID, std::string> names;
            for (entt::entity handle : Scenes::GetCurrent()->GetView<TransformComponent>()) {
                Entity entity(handle, Scenes::GetCurrent());
                names[entity.GetComponent<IdentityComponent>().ID] = entity.GetName();
            }

            return names;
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

    TEST_CASE("A dropped key is still there, whole and where it stood in the world") {
        s_AddMore = [](Scene& scene) {
            auto& table = scene.CreateEntity("Table").GetComponent<TransformComponent>();
            table.Translation.X = 10.0f;
            table.Rotation.Z = s_QuarterTurn;
            table.Scale = Vec3f(2.0f, 2.0f, 2.0f);
        };
        Game game;
        ScriptTypes::Register<DoorScript>("DoorScript");
        Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key);
        key.AddComponent<PersistentComponent>(Str::Key).GetValues().Set(Str::GaveItem, true);
        key.AddComponent<Door>().Paint = "gold";
        key.AddComponent<NativeScriptComponent>().Bind<DoorScript>();
        key.GetComponent<TransformComponent>().Translation.X = 2.0f;
        key.GetComponent<TransformComponent>().InheritScale = true;
        key.SetParent(Game::Find("Table"));
        Scenes::GetCurrent()->CreateEntity("Ring").SetParent(key);
        Game::Find(Str::KeyDoor).GetComponent<Door>().Opener = key;

        Thane::GUID id = key.GetComponent<IdentityComponent>().ID;
        for (int visit = 0; visit < 2; visit++) {
            s_SeenByScript.clear();
            Game::LeaveAndReturn();
            CHECK(Game::Stored()["Added"].size() == 1);
            CHECK(s_SeenByScript.size() == 2);

            key = Scenes::GetCurrent()->FindEntity(id);
            REQUIRE(key);
            CHECK(key.GetName() == Str::Key);
            CHECK(key.GetComponent<Door>().Paint == "gold");
            CHECK(key.GetComponent<PersistentComponent>().GetValues().Get(Str::GaveItem, false));
            CHECK(key.GetComponent<TransformComponent>().Translation.X == doctest::Approx(10.0f));
            CHECK(key.GetComponent<TransformComponent>().Translation.Y == doctest::Approx(4.0f));
            CHECK(key.GetComponent<TransformComponent>().Rotation.Z == doctest::Approx(s_QuarterTurn));
            CHECK(key.GetComponent<TransformComponent>().Scale.X == doctest::Approx(2.0f));
            CHECK_FALSE(key.GetParent());
            CHECK(Game::Find("Ring").GetParent() == key);
            CHECK(Game::Find(Str::KeyDoor).GetComponent<Door>().Opener == key);
        }

        Scenes::GetCurrent()->RemoveEntity(key);
        Game::LeaveAndReturn();
        CHECK_FALSE(Game::Find(Str::Key));
        CHECK_FALSE(Game::Stored()["Added"]);
    }

    TEST_CASE("Two with one name get a number, and both are kept") {
        Game game;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Coin));
        for (int i = 0; i < 2; i++)
            Scenes::GetCurrent()->CreateEntity(Str::Coin).AddComponent<PersistentComponent>(Str::Coin);

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK(Game::Stored()["Added"].size() == 2);
            CHECK(Game::Stored()["Removed"].size() == 1);
            CHECK(Game::Find(Str::Coin).GetComponent<PersistentComponent>().Name == "Coin1");
            CHECK(Game::Find("Coin1").GetComponent<PersistentComponent>().Name == "Coin2");
        }
    }

    TEST_CASE("A name is free again once its owner is gone") {
        Game game;
        for (int i = 0; i < 3; i++) {
            Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key);
            key.AddComponent<PersistentComponent>();
            Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
            CHECK(key.GetComponent<PersistentComponent>().Name == Str::Key);
            Scenes::GetCurrent()->RemoveEntity(key);
        }
    }

    TEST_CASE("Something that was made can link to what the scene builds, kept or not") {
        for (const char* target : { Str::KeyDoor, Str::Plain, "Lamp" }) {
            CAPTURE(target);
            s_AddMore = [](Scene& scene) { scene.CreateEntity("Lamp").SetParent(Game::Find(Str::Plain)); };
            Game game;
            Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key);
            key.AddComponent<PersistentComponent>();
            key.AddComponent<Door>().Opener = Game::Find(target);
            Game::LeaveAndReturn();
            REQUIRE(Game::Find(target));
            CHECK(Game::Find(Str::Key).GetComponent<Door>().Opener == Game::Find(target));
        }
    }

    TEST_CASE("What a scene builds has the same ID at each visit, and nothing else has it") {
        s_AddMore = [](Scene& scene) {
            for (const char* room : { "Hall", "Cellar" }) {
                Entity parent = scene.CreateEntity(room);
                scene.CreateEntity("Lamp").SetParent(parent);
            }

            scene.CreateEntity("Copy").AddComponent<PersistentComponent>(Str::Plain);
        };

        Game game;
        const std::map<Thane::GUID, std::string> names = Game::FindNamesByID();
        CHECK(names.size() == 9);

        Game::LeaveAndReturn();
        CHECK(Game::FindNamesByID() == names);
    }

    TEST_CASE("What is made when the scene is entered has the same ID, whoever is there with the same name") {
        Entity made;
        Listener making = Events::Listen<SceneEntered>([&](const SceneEntered& entered) {
            if (Scenes::GetCurrentName() == Str::Temple)
                made = entered.Scene.CreateEntity(Str::Key);
        });

        Game game;
        const Thane::GUID id = made.GetComponent<IdentityComponent>().ID;
        Game::GoTo(Str::Town);
        Scenes::GetCurrent()->CreateEntity(Str::Key).AddComponent<PersistentComponent>(Str::Key, Reach::EveryScene);

        Game::GoTo(Str::Temple);
        CHECK(made.GetName() != Str::Key);
        CHECK(made.GetComponent<IdentityComponent>().ID == id);
    }

    TEST_CASE("One of every scene has the same ID in every scene file") {
        TempFolder folder;
        AssetTypes::Register<SceneAsset>();
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));

        Game game;
        std::vector<Thane::GUID> ids;
        for (const char* name : { Str::Cave, "Den" }) {
            Scene scene { RenderPassSpecification() };
            scene.CreateEntity("Hero").AddComponent<PersistentComponent>("Hero", Reach::EveryScene);
            Ref<SceneAsset> file = CreateRef<SceneAsset>();
            file->SetCodeName(name);
            file->CopyFrom(scene);
            REQUIRE(AssetManager::Save(file, std::string(name) + ".thicket"));

            Storage::Reset(Lifetime::Playthrough);
            Game::GoTo(name);
            ids.push_back(Game::Find("Hero").GetComponent<IdentityComponent>().ID);
            Storage::Reset(Lifetime::Playthrough);
        }
        CHECK(ids[0] == ids[1]);

        Scenes::Shutdown();
        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("What is made in SceneEntered is there once after it was moved, also without a persistent name") {
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (Scenes::GetCurrentName() == Str::Temple)
                entered.Scene.CreateEntity("Chest").AddComponent<PersistentComponent>();
        });

        for (bool isMoved : { true, false }) {
            CAPTURE(isMoved);
            Game game;
            if (isMoved)
                Game::Find("Chest").SetParent(Game::Find(Str::Plain));
            else
                Game::Find("Chest").GetComponent<PersistentComponent>().Lifetime = Lifetime::Run;

            for (int visit = 0; visit < 2; visit++) {
                Game::LeaveAndReturn();
                CHECK(Scenes::GetCurrent()->GetView<TransformComponent>().size() == 5);
                CHECK(Game::Find("Chest"));
            }
        }
    }

    TEST_CASE("What was made is kept as long as its lifetime, and not after a reset") {
        Game game;
        for (Lifetime lifetime : { Lifetime::Profile, Lifetime::Playthrough }) {
            Entity made = Scenes::GetCurrent()->CreateEntity(lifetime == Lifetime::Profile ? "Record" : Str::Key);
            made.AddComponent<PersistentComponent>().Lifetime = lifetime;
        }

        Storage::Reset(Lifetime::Playthrough);
        Game::LeaveAndReturn();
        CHECK(Game::Find("Record"));
        CHECK_FALSE(Game::Find(Str::Key));
    }

    TEST_CASE("What is inside something that was made is stored with it, once") {
        Game game;
        Entity chest = Scenes::GetCurrent()->CreateEntity("Chest"), key = Scenes::GetCurrent()->CreateEntity(Str::Key);
        chest.AddComponent<PersistentComponent>("Chest");
        key.AddComponent<PersistentComponent>(Str::Key);
        key.SetParent(chest);

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK(Game::Stored()["Added"].size() == 1);
            CHECK(Game::Find(Str::Key).GetParent() == Game::Find("Chest"));
            CHECK(Game::Find(Str::Key).GetComponent<PersistentComponent>().Name == Str::Key);
        }
    }

    TEST_CASE("What the scene builds is there once, also when it was put into something that was made") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Lamp").SetParent(Game::Find(Str::Coin)); };
        Game game;
        Entity chest = Scenes::GetCurrent()->CreateEntity("Chest");
        chest.AddComponent<PersistentComponent>();
        Game::Find(Str::Coin).SetParent(chest);
        Game::Find(Str::Plain).SetParent(chest);

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK(Scenes::GetCurrent()->GetView<TransformComponent>().size() == 6);
            CHECK(Game::Find(Str::Coin).GetParent() == Game::Find("Chest"));
            CHECK(Game::Find("Lamp").GetParent() == Game::Find(Str::Coin));
            CHECK_FALSE(Game::Find(Str::Plain).GetParent());
        }
    }

    TEST_CASE("What was put into something the scene builds is still in it, and moves with it") {
        Game game;
        Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key);
        key.AddComponent<PersistentComponent>();
        key.SetParent(Game::Find(Str::KeyDoor));
        key.GetComponent<TransformComponent>().Translation.X = 1.0f;
        Game::Find(Str::Coin).SetParent(Game::Find(Str::KeyDoor));

        for (int visit = 1; visit < 3; visit++) {
            Game::Find(Str::KeyDoor).GetComponent<TransformComponent>().Translation.X = 5.0f * (float)visit;
            Game::LeaveAndReturn();
            CHECK(Game::Find(Str::Key).GetParent() == Game::Find(Str::KeyDoor));
            CHECK(Game::Find(Str::Key).GetComponent<TransformComponent>().Translation.X == 1.0f);
            CHECK(Game::Find(Str::Coin).GetParent() == Game::Find(Str::KeyDoor));
        }

        Game::Find(Str::Key).ClearParent();
        Game::LeaveAndReturn();
        CHECK_FALSE(Game::Find(Str::Key).GetParent());
    }

    TEST_CASE("What was put into something keeps its name in there, whoever has it elsewhere") {
        Game game;
        Scene& scene = *Scenes::GetCurrent();
        scene.CreateEntity(Str::Key).AddComponent<PersistentComponent>();
        for (const char* parent : { Str::KeyDoor, Str::Coin }) {
            Entity key = scene.CreateEntity("Loose");
            key.AddComponent<PersistentComponent>();
            key.SetParent(Game::Find(parent));
            key.SetName(Str::Key);
        }

        Game::LeaveAndReturn();
        for (const char* parent : { Str::KeyDoor, Str::Coin })
            CHECK(Game::Find(parent).GetComponent<ChildrenComponent>().Children.front().GetName() == Str::Key);
    }

    TEST_CASE("What was put into something that is made in SceneEntered is still in it") {
        Listener making = Events::Listen<SceneEntered>([](const SceneEntered& entered) {
            if (Scenes::GetCurrentName() == Str::Temple)
                entered.Scene.CreateEntity("Chest").AddComponent<PersistentComponent>("Chest");
        });

        Game game;
        Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key);
        key.AddComponent<PersistentComponent>();
        key.SetParent(Game::Find("Chest"));
        key.GetComponent<TransformComponent>().Translation.X = 1.0f;

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK(Game::Find(Str::Key).GetParent() == Game::Find("Chest"));
            CHECK(Game::Find(Str::Key).GetComponent<TransformComponent>().Translation.X == 1.0f);
        }
    }

    TEST_CASE("A parent that is broken in the data is an error, and what was in it is still there") {
        const std::string box = "7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71", bag = "7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a72";
        for (const auto& [parentOfBox, message] : {
                 std::pair<std::string, std::string>("7", "The parent of Box is broken"),
                 { "{ Id: " + bag + ", Transform: { Translation: far } }", "The parent of Box is broken" },
                 { "{ Id: " + box + " }", "Box can't be in Box again" },
                 { "{ Id: " + bag + " }", "Bag can't be in Box again" } }) {
            CAPTURE(parentOfBox);
            Game game;
            Game::GoTo(Str::Town);
            const std::string rest = ", Components: { Persistent: {}, Transform: { Translation: [6, 0, 0], Rotation: [0, 0, 0], Scale: [1, 1, 1] } } }";
            const std::string parentOfBag = message.substr(0, 3) == "Bag" ? ", Parent: { Id: " + box + " }" : "";
            REQUIRE(Storage::GetForScene(Str::Temple, Lifetime::Playthrough).Load(YAML::Load(
                "Added: [{ Name: Box, Id: " + box + ", Parent: " + parentOfBox + rest + ", { Name: Bag, Id: " + bag + parentOfBag + rest + "]")));

            ErrorLog log;
            Game::GoTo(Str::Temple);
            REQUIRE(log.Errors.size() == 1);
            CHECK(log.Errors[0].find(message) != std::string::npos);
            REQUIRE(Game::Find("Bag"));
            CHECK(Game::Find("Box").GetWorldTransform().Translation.X == (message.substr(0, 3) == "Bag" ? 12.0f : 6.0f));
        }
    }

    TEST_CASE("Something is kept on its own if what it is in isn't, or not as long") {
        Game game;
        Scene& scene = *Scenes::GetCurrent();
        Entity nameless = scene.CreateEntity(), box = scene.CreateEntity("Box");
        nameless.AddComponent<PersistentComponent>();
        box.AddComponent<PersistentComponent>().Lifetime = Lifetime::Run;

        for (Entity parent : { nameless, box }) {
            Entity key = scene.CreateEntity(parent == box ? "BoxKey" : Str::Key);
            key.AddComponent<PersistentComponent>();
            key.SetParent(parent);
        }

        box.GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::LeaveAndReturn();
        CHECK(Game::Find("BoxKey").GetParent() == Game::Find("Box"));

        Game::GoTo(Str::Town);
        Storage::Reset(Lifetime::Run);
        Game::GoTo(Str::Temple);
        CHECK_FALSE(Game::Find("Box"));
        CHECK(Game::Find(Str::Key));
        CHECK(Game::Find("BoxKey").GetComponent<TransformComponent>().Translation.X == 3.0f);
    }

    TEST_CASE("Keep and Forget count for what was made, and for what is in it") {
        WarningLog log;
        Game game;
        Entity chest = Scenes::GetCurrent()->CreateEntity("Chest"), key = Scenes::GetCurrent()->CreateEntity(Str::Key);
        for (Entity entity : { chest, key }) {
            entity.AddComponent<Door>().Paint = "gold";
            entity.AddComponent<TextComponent>("Shiny");
            entity.AddComponent<Unregistered>();
        }

        chest.AddComponent<PersistentComponent>().Keep<TextComponent>();
        key.AddComponent<PersistentComponent>().Forget<Door, Unregistered>();
        key.SetParent(chest);
        CHECK(log.Warnings.empty());

        Entity ring = Scenes::GetCurrent()->CreateEntity("Ring");
        ring.AddComponent<Unregistered>();
        ring.SetParent(key);
        Game::LeaveAndReturn();
        for (const char* name : { "Chest", Str::Key }) {
            CHECK_FALSE(Game::Find(name).HasComponent<Door>());
            CHECK(Game::Find(name).HasComponent<TextComponent>());
        }

        REQUIRE(log.Warnings.size() == 1);
        CHECK(log.Warnings[0].find("Ring") != std::string::npos);
    }

    TEST_CASE("Something that was taken out of its parent stands on its own, where it was left") {
        for (bool isShelfRemoved : { false, true }) {
            CAPTURE(isShelfRemoved);
            s_AddMore = [](Scene& scene) {
                Entity shelf = scene.CreateEntity("Shelf"), jar = scene.CreateEntity("Jar"), cart = scene.CreateEntity("Cart");
                shelf.GetComponent<TransformComponent>().Translation.X = 5.0f;
                cart.GetComponent<TransformComponent>().Translation.X = 10.0f;
                shelf.AddComponent<PersistentComponent>();
                jar.AddComponent<PersistentComponent>();
                jar.GetComponent<TransformComponent>().Translation.X = 12.0f;
                jar.SetParent(shelf);
            };

            Game game;
            for (const char* name : { "Jar", Str::Coin }) {
                Game::Find(name).GetComponent<TransformComponent>().Translation.X = 2.0f;
                Game::Find(name).SetParent(Game::Find("Cart"));
            }

            Game::Find("Shelf").GetComponent<TransformComponent>().Translation.X = 30.0f;
            if (isShelfRemoved)
                Scenes::GetCurrent()->RemoveEntity(Game::Find("Shelf"));

            for (int visit = 0; visit < 2; visit++) {
                Game::LeaveAndReturn();
                CHECK(Game::Find("Shelf").IsValid() == !isShelfRemoved);
                for (const char* name : { "Jar", Str::Coin }) {
                    REQUIRE(Game::Find(name));
                    CHECK_FALSE(Game::Find(name).GetParent());
                    CHECK(Game::Find(name).GetComponent<TransformComponent>().Translation.X == doctest::Approx(12.0f));
                }
            }
        }
    }

    TEST_CASE("What is inside something that was moved moves with it, however long it is kept") {
        for (Lifetime lifetime : { Lifetime::Playthrough, Lifetime::Profile }) {
            CAPTURE((int)lifetime);
            s_AddMore = [lifetime](Scene& scene) {
                Entity shelf = scene.CreateEntity("Shelf"), board = scene.CreateEntity("Board"), jar = scene.CreateEntity("Jar");
                shelf.AddComponent<PersistentComponent>();
                jar.AddComponent<PersistentComponent>().Lifetime = lifetime;
                jar.AddComponent<Door>();
                board.SetParent(shelf);
                jar.SetParent(board);
                shelf.SetParent(Game::Find(Str::Plain));
            };

            Game game;
            Game::Find("Shelf").ClearParent();
            Game::Find("Shelf").GetComponent<TransformComponent>().Translation.X = 7.0f;
            Game::Find("Jar").GetComponent<Door>().Paint = "gold";

            for (int visit = 0; visit < 2; visit++) {
                Game::LeaveAndReturn();
                CHECK(Scenes::GetCurrent()->GetView<TransformComponent>().size() == 7);
                REQUIRE(Game::Find("Jar"));
                CHECK(Game::Find("Jar").GetComponent<Door>().Paint == "gold");
                CHECK(Game::Find("Jar").GetWorldTransform().Translation.X == 7.0f);
            }
        }
    }

    TEST_CASE("Something that was taken out can be put back") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Lamp").SetParent(Game::Find(Str::Coin)); };
        Game game;
        Game::Find("Lamp").AddComponent<PersistentComponent>();
        Game::Find("Lamp").ClearParent();

        Game::LeaveAndReturn();
        CHECK(Game::Find("Lamp").HasComponent<PersistentComponent>());
        CHECK_FALSE(Game::Find("Lamp").GetParent());

        Game::Find("Lamp").SetParent(Game::Find(Str::Coin));
        Game::LeaveAndReturn();
        CHECK(Game::Find("Lamp").GetParent() == Game::Find(Str::Coin));
    }

    TEST_CASE("A component that was removed stays gone, also if the entity became persistent later") {
        s_AddMore = [](Scene& scene) { Game::Find(Str::Plain).AddComponent<TextComponent>("Closed"); };
        Game game;
        for (int visit = 0; visit < 2; visit++) {
            Game::Find(Str::Plain).AddComponent<PersistentComponent>();
            if (visit == 0)
                Game::Find(Str::Plain).RemoveComponent<TextComponent>();

            Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
            CHECK_FALSE(Game::Find(Str::Plain).HasComponent<TextComponent>());
            Game::LeaveAndReturn();
            CHECK(Game::Find(Str::Plain).HasComponent<TextComponent>());
        }
    }

    TEST_CASE("What changes right before or after something becomes persistent is kept") {
        for (bool isBefore : { true, false }) {
            CAPTURE(isBefore);
            Game game;
            Entity plain = Game::Find(Str::Plain);
            if (isBefore)
                plain.GetComponent<TransformComponent>().Translation.X = 1.0f;
            plain.AddComponent<PersistentComponent>();
            if (!isBefore)
                plain.GetComponent<TransformComponent>().Translation.X = 1.0f;
            Game::LeaveAndReturn();

            Game::Find(Str::Plain).AddComponent<PersistentComponent>();
            Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
            CHECK(Game::Find(Str::Plain).GetComponent<TransformComponent>().Translation.X == 1.0f);
        }
    }

    TEST_CASE("Something from the scene can become persistent later") {
        Game game;
        for (int visit = 0; visit < 2; visit++) {
            Entity plain = Game::Find(Str::Plain);
            plain.AddComponent<PersistentComponent>(Str::Plain);
            Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
            CHECK(plain.GetComponent<TransformComponent>().Translation.X == (float)visit);

            plain.GetComponent<TransformComponent>().Translation.X = 1.0f;
            Game::LeaveAndReturn();
            CHECK_FALSE(Game::Stored()["Added"]);
        }
    }

    TEST_CASE("What became persistent later and was removed stays gone") {
        Game game;
        Game::Find(Str::Plain).AddComponent<PersistentComponent>();
        Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Plain));

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK_FALSE(Game::Find(Str::Plain));
        }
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

    TEST_CASE("A new name is kept, and the entity is still the same one") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity(Str::Key).AddComponent<PersistentComponent>(); };
        Game game;
        const Thane::GUID keyID = Game::Find(Str::Key).GetComponent<IdentityComponent>().ID;
        Game::Find(Str::Key).GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::Find(Str::Key).SetName(Str::Cave);
        Game::Find(Str::KeyDoor).SetName(Str::Wall);

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK_FALSE(Game::Find(Str::Key));
            REQUIRE(Game::Find(Str::Cave));
            CHECK(Game::Find(Str::Cave).GetComponent<IdentityComponent>().ID == keyID);
            CHECK(Game::Find(Str::Cave).GetComponent<TransformComponent>().Translation.X == 3.0f);
            CHECK(Scenes::GetCurrent()->FindPersistent(Str::KeyDoor) == Game::Find(Str::Wall));
        }

        Game::Find(Str::Cave).SetName(Str::Key);
        Game::Find(Str::Wall).SetName(Str::KeyDoor);
        Game::LeaveAndReturn();
        CHECK(Game::Find(Str::Key));
        CHECK(Game::Find(Str::KeyDoor));
        CHECK_FALSE(Game::Stored()["Changed"][Str::KeyDoor]["Name"]);
    }

    TEST_CASE("Two that swapped their names keep them, and a new name is kept when the entity became persistent later") {
        Game game;
        Entity coin = Game::Find(Str::Coin), jeremy = Game::Find(Str::Jeremy), plain = Game::Find(Str::Plain);
        coin.SetName(Str::Cave);
        jeremy.SetName(Str::Coin);
        coin.SetName(Str::Jeremy);
        plain.SetName(Str::Town);
        plain.AddComponent<PersistentComponent>(Str::Plain);

        for (int visit = 0; visit < 2; visit++) {
            Game::LeaveAndReturn();
            CHECK(Scenes::GetCurrent()->FindPersistent(Str::Coin).GetName() == Str::Jeremy);
            CHECK(Scenes::GetCurrent()->FindPersistent(Str::Jeremy).GetName() == Str::Coin);

            REQUIRE(Game::Find(Str::Plain));
            Game::Find(Str::Plain).AddComponent<PersistentComponent>(Str::Plain);
            Scenes::GetCurrent()->OnUpdateRuntime(0.0f);
            CHECK(Game::Find(Str::Town));
        }
    }

    TEST_CASE("In a scene file, an entity is known by its ID, so two can have one name") {
        TempFolder folder;
        AssetTypes::Register<SceneAsset>();
        REQUIRE(AssetManager::Open(folder.Path(), "raw"));

        Game game;
        Thane::GUID door;
        {
            Scene scene { RenderPassSpecification() };
            for (const char* room : { "Hall", "Cellar" }) {
                Entity parent = scene.CreateEntity(room), chest = scene.CreateEntity("Chest"), coin = scene.CreateEntity(Str::Coin);
                chest.AddComponent<PersistentComponent>();
                coin.AddComponent<PersistentComponent>();
                chest.SetParent(parent);
                coin.SetParent(parent);
                door = chest.GetComponent<IdentityComponent>().ID;
            }

            Ref<SceneAsset> file = CreateRef<SceneAsset>();
            file->SetCodeName(Str::Cave);
            file->CopyFrom(scene);
            REQUIRE(AssetManager::Save(file, "Cave.thicket"));
        }

        Game::GoTo(Str::Cave);
        CHECK(Scenes::GetCurrent()->FindPersistent("Chest"));
        Game::GoTo(Str::Town);

        Listener adding = Events::Listen<SceneEntered>([](const SceneEntered& entered) { entered.Scene.CreateEntity("Added").AddComponent<PersistentComponent>(); });
        Game::GoTo(Str::Cave);
        Scenes::GetCurrent()->FindEntity(door).GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::Find("Added").GetComponent<TransformComponent>().Translation.X = 4.0f;
        Scenes::GetCurrent()->RemoveEntity(Game::Find(Str::Coin));

        Game::GoTo(Str::Town);
        Game::GoTo(Str::Cave);
        CHECK(Scenes::GetCurrent()->FindEntity(door).GetComponent<TransformComponent>().Translation.X == 3.0f);
        CHECK(Game::Find("Added").GetComponent<TransformComponent>().Translation.X == 4.0f);
        CHECK(Scenes::GetCurrent()->GetView<PersistentComponent>().size() == 4);

        Scenes::Shutdown();
        AssetManager::Open(folder / "missing", "raw");
    }

    TEST_CASE("Without a name of its own, it is kept by the entity's name") {
        s_AddMore = [](Scene& scene) { scene.CreateEntity("Chest").AddComponent<PersistentComponent>(); };
        Game game;
        Game::Find("Chest").GetComponent<TransformComponent>().Translation.X = 3.0f;
        Game::LeaveAndReturn();
        CHECK(Game::Find("Chest").GetComponent<TransformComponent>().Translation.X == 3.0f);
    }

    TEST_CASE("What was just made is found by its name, right away") {
        Game game;
        Entity key = Scenes::GetCurrent()->CreateEntity(Str::Key), chest = Scenes::GetCurrent()->CreateEntity("Chest");
        key.AddComponent<PersistentComponent>();
        chest.AddComponent<PersistentComponent>("Loot");

        CHECK(Scenes::GetCurrent()->FindPersistent(Str::Key) == key);
        CHECK(Scenes::GetCurrent()->FindPersistent("Loot") == chest);
        CHECK_FALSE(Scenes::GetCurrent()->FindPersistent("Chest"));
        CHECK_FALSE(Scenes::GetCurrent()->FindPersistent(Str::Plain));
    }

    TEST_CASE("With two of one name, the persistent name counts first, then the one that was there first") {
        Game game;
        Scene& scene = *Scenes::GetCurrent();
        Entity loot = scene.CreateEntity("Loot"), chest = scene.CreateEntity("Chest"), other = scene.CreateEntity("Other");
        loot.AddComponent<PersistentComponent>();
        chest.AddComponent<PersistentComponent>("Loot");
        other.AddComponent<PersistentComponent>("Loot");
        CHECK(scene.FindPersistent("Loot") == chest);
        CHECK_FALSE(scene.FindPersistent(""));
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
