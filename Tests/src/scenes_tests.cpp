#include <doctest/doctest.h>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Town    );
    Str( House   );
    Str( Hous    );
    Str( Cave    );
    Str( Person  );
    Str( Door    );

    constexpr char s_CaveFile[] = "Cave.thicket";

    std::string s_Heard;

    class Person : public NativeScript {
    protected:
        void OnCreate() override { s_Heard += "OnCreate "; }
        void OnUpdate(float ts) override { s_Heard += "OnUpdate "; }

        void OnDestroy() override {
            CHECK(Scenes::GetCurrent() == GetScene());
            s_Heard += "OnDestroy ";
        }
    };

    class SceneLog : public EventListener<SceneLeaving, SceneEntered> {
    protected:
        void OnEvent(const SceneLeaving& leaving) override {
            CHECK(Scenes::GetCurrent() == &leaving.Scene);
            s_Heard += "Leaving:" + Scenes::GetCurrentName() + " ";
        }

        void OnEvent(const SceneEntered& entered) override {
            CHECK(Scenes::GetCurrent() == &entered.Scene);
            s_Heard += "Entered:" + Scenes::GetCurrentName() + " ";
        }
    };

    void BuildTown(Scene& scene) {
        CHECK(Scenes::GetCurrent() == &scene);
        s_Heard += "Build ";
        scene.CreateEntity(Str::Person).AddComponent<NativeScriptComponent>().Bind<Person>();
    }

    void BuildHouse(Scene& scene) {
        s_Heard += "Build ";
        scene.CreateEntity(Str::Door);
    }

    struct Game {
        Game(const std::string& startScene = Str::Town) {
            AssetTypes::Register<SceneAsset>();
            ComponentTypes::RegisterEngineTypes();
            REQUIRE(AssetManager::Open(Folder.Path(), "raw"));

            Scenes::Use({ { Str::Town, BuildTown }, { Str::House, BuildHouse } }, Scenes::GetID(startScene));
            s_Heard.clear();
        }

        ~Game() {
            Scenes::Shutdown();
            AssetManager::Open(Folder / "missing", "raw");
        }

        Ref<SceneAsset> AddCave() {
            Scene scene { RenderPassSpecification() };
            scene.CreateEntity(Str::Door);

            Ref<SceneAsset> cave = CreateRef<SceneAsset>();
            cave->SetCodeName(Str::Cave);
            cave->CopyFrom(scene);
            REQUIRE(AssetManager::Save(cave, s_CaveFile));

            return cave;
        }

        static void RunFrame() {
            Scenes::OnFixedUpdate(0.1f);
            Scenes::OnUpdate(0.1f);
            Scenes::ApplySwitch();
        }

        TempFolder Folder;
    };
}

TEST_SUITE("Scenes") {
    TEST_CASE("The start scene is entered, and a game without one has no scene") {
        Game game;
        Scenes::Start();
        CHECK(Scenes::GetCurrentName() == Str::Town);
        CHECK(s_Heard == "Build OnCreate ");

        Scenes::Shutdown();
        CHECK(Scenes::GetCurrent() == nullptr);

        Scenes::Start();
        Game::RunFrame();
        CHECK(Scenes::GetCurrent() == nullptr);
    }

    TEST_CASE("A switch waits for the end of the frame, then everyone hears it in order") {
        Game game;
        Scenes::Start();
        SceneLog log;
        s_Heard.clear();

        CHECK(Scenes::Switch(Str::House));
        CHECK(Scenes::GetCurrentName() == Str::Town);

        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
        CHECK(s_Heard == "OnUpdate Leaving:Town OnDestroy Build Entered:House ");

        s_Heard.clear();
        CHECK(Scenes::Switch(Str::Town));
        Game::RunFrame();
        CHECK(s_Heard == "Leaving:House Build Entered:Town OnCreate ");
    }

    TEST_CASE("A switch to the same scene builds it again") {
        Game game;
        Scenes::Start();
        Scenes::GetCurrent()->CreateEntity(Str::Door);

        CHECK(Scenes::Switch(Str::Town));
        Game::RunFrame();
        CHECK(Scenes::GetCurrent()->GetView<TransformComponent>().size() == 1);
    }

    TEST_CASE("The first switch of a frame counts, and none is taken while one runs") {
        Game game;
        Scenes::Start();
        CHECK(Scenes::Switch(Str::House));
        CHECK_FALSE(Scenes::Switch(Str::Town));

        bool isTaken = true;
        Listener leaving = Events::Listen<SceneLeaving>([&](const SceneLeaving&) { isTaken = Scenes::Switch(Str::Town); });
        Game::RunFrame();
        CHECK_FALSE(isTaken);
        CHECK(Scenes::GetCurrentName() == Str::House);
    }

    TEST_CASE("A switch in SceneEntered counts at the end of the next frame") {
        Game game;
        Listener entered = Events::Listen<SceneEntered>([](const SceneEntered&) {
            if (Scenes::GetCurrentName() == Str::Town)
                CHECK(Scenes::Switch(Str::House));
        });

        Scenes::Start();
        CHECK(Scenes::GetCurrentName() == Str::Town);
        Game::RunFrame();
        CHECK(Scenes::GetCurrentName() == Str::House);
    }

    TEST_CASE("A name that isn't a scene is refused, with the closest one") {
        Game game;
        ErrorLog log;
        CHECK_FALSE(Scenes::Switch(Str::Hous));
        REQUIRE(log.Errors.size() == 1);
        CHECK(log.Errors[0].find("The closest is House") != std::string::npos);
    }

    TEST_CASE("A scene from a file is entered by name, and starts by its ID or its name") {
        Game game(Str::Cave);
        Thane::GUID id = game.AddCave()->GetID();
        Scenes::Start();
        CHECK(Scenes::GetCurrentName() == Str::Cave);

        CHECK(Scenes::Switch(Str::Town));
        Game::RunFrame();
        CHECK(Scenes::Switch(Str::Cave));
        Game::RunFrame();
        CHECK(Scenes::GetCurrent()->GetView<TransformComponent>().size() == 1);

        Scenes::Shutdown();
        Scenes::Use({}, id);
        Scenes::Start();
        CHECK(Scenes::GetCurrentName() == Str::Cave);
    }

    TEST_CASE("A broken file leaves the old scene, and nobody hears about it") {
        Game game;
        game.AddCave();
        Scenes::Start();
        Scene* town = Scenes::GetCurrent();
        SceneLog heard;
        s_Heard.clear();

        REQUIRE(SaveFile(game.Folder / "assets" / s_CaveFile, "just words"));
        CHECK(Scenes::Switch(Str::Cave));

        ErrorLog log;
        Scenes::ApplySwitch();
        CHECK_FALSE(log.Errors.empty());
        CHECK(Scenes::GetCurrent() == town);
        CHECK(s_Heard.empty());

        CHECK(Scenes::Switch(Str::House));
    }

    TEST_CASE("A game that begins in a scene with a broken file begins in the start scene instead") {
        Game game;
        game.AddCave();
        REQUIRE(SaveFile(game.Folder / "assets" / s_CaveFile, "just words"));
        CHECK(Scenes::Switch(Str::Cave));

        ErrorLog log;
        Scenes::Start();
        CHECK_FALSE(log.Errors.empty());
        CHECK(Scenes::GetCurrentName() == Str::Town);
        CHECK(Scenes::GetEntry().Reason == EntryReason::Start);
    }

    TEST_CASE("Two scenes with one name, or a scene without a function, are errors at the start") {
        Game game;
        game.AddCave();

        ErrorLog log;
        Scenes::Use({ { Str::Town, BuildTown }, { Str::Town, BuildHouse }, { Str::Cave, BuildHouse }, { Str::House, nullptr } }, Scenes::GetID(Str::Town));
        CHECK(log.Errors.size() == 3);

        s_Heard.clear();
        Scenes::Start();
        CHECK(s_Heard == "Build OnCreate ");
        CHECK_FALSE(Scenes::Switch(Str::House));
    }

    TEST_CASE("A start scene that is gone is an error") {
        Game game(Str::Cave);
        ErrorLog log;
        Scenes::Start();
        CHECK(log.Errors.size() == 1);
        CHECK(Scenes::GetCurrent() == nullptr);
    }

    TEST_CASE("The scene stops when the app closes") {
        Game game;
        Scenes::Start();
        s_Heard.clear();

        Scenes::Shutdown();
        CHECK(s_Heard == "OnDestroy ");
    }
}
