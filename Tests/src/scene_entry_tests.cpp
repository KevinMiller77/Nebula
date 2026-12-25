#include <doctest/doctest.h>

#include <Thane.h>

#include "warning_log.h"

using namespace Thane;

namespace {
    Str( Town      );
    Str( House     );

    Str( FrontDoor );
    Str( BackDoor  );
    Str( Window    );
    Str( Frame     );
    Str( Offset    );

    void AddPoint(Scene& scene, const std::string& name, float x, bool isDefault = false) {
        Entity point = scene.CreateEntity(name);
        point.AddComponent<EntryPointComponent>(isDefault);
        point.GetComponent<TransformComponent>().Translation.X = x;
    }

    void BuildTown(Scene& scene) {}

    void BuildHouse(Scene& scene) {
        AddPoint(scene, Str::BackDoor, 1.0f);
        AddPoint(scene, Str::FrontDoor, 2.0f, true);
    }

    struct Game {
        Game(const std::function<void(Scene&)>& buildHouse = BuildHouse) {
            Scenes::Use({ { Str::Town, BuildTown }, { Str::House, buildHouse } }, Scenes::GetID(Str::Town));
            Scenes::Start();
        }

        ~Game() { Scenes::Shutdown(); }

        static void EnterHouse(const std::string& entryPoint = "") {
            REQUIRE(Scenes::Switch(Str::House, { .EntryPoint = entryPoint }));
            Scenes::ApplySwitch();
        }

        static float FindPointX() { return Scenes::GetEntryPoint().GetComponent<TransformComponent>().Translation.X; }
    };
}

TEST_SUITE("Scene entry") {
    TEST_CASE("A start has no scene before it") {
        Game game;
        CHECK(Scenes::GetEntry().Reason == EntryReason::Start);
        CHECK(Scenes::GetEntry().From.empty());
        CHECK_FALSE(Scenes::GetEntryPoint());
    }

    TEST_CASE("A switch says where from, where to and what for, for the whole visit") {
        Game game;

        std::string heard;
        Listener leaving = Events::Listen<SceneLeaving>([&](const SceneLeaving&) { heard += Scenes::GetEntry().EntryPoint + " "; });
        Listener entered = Events::Listen<SceneEntered>([&](const SceneEntered& event) { heard += event.Entry.EntryPoint + " " + event.Entry.From + " "; });

        CHECK(Scenes::Switch(Str::House, { .EntryPoint = Str::BackDoor, .Values = { { Str::Offset, 3.5f } } }));
        CHECK(Scenes::GetEntry().EntryPoint.empty());

        Scenes::ApplySwitch();
        CHECK(heard == " BackDoor Town ");
        CHECK(Scenes::GetEntry().Reason == EntryReason::Switch);
        CHECK(Scenes::GetEntry().Values.Get(Str::Offset, 0.0f) == 3.5f);
        CHECK(Game::FindPointX() == 1.0f);
    }

    TEST_CASE("Reload enters the scene again as it was entered") {
        Game game;
        CHECK(Scenes::Switch(Str::House, { .EntryPoint = Str::BackDoor, .Values = { { Str::Offset, 3.5f } } }));
        Scenes::ApplySwitch();
        Scene* before = Scenes::GetCurrent();

        CHECK(Scenes::Reload());
        Scenes::ApplySwitch();
        CHECK(Scenes::GetCurrent() != before);
        CHECK(Scenes::GetCurrentName() == Str::House);

        const SceneEntry& entry = Scenes::GetEntry();
        CHECK(entry.Reason == EntryReason::Reload);
        CHECK(entry.From == Str::Town);
        CHECK(entry.EntryPoint == Str::BackDoor);
        CHECK(entry.Values.Get(Str::Offset, 0.0f) == 3.5f);
    }

    TEST_CASE("Without a scene there is nothing to reload, and no entry point") {
        Scenes::Shutdown();
        CHECK_FALSE(Scenes::Reload());
        CHECK_FALSE(Scenes::GetEntryPoint());
    }

    TEST_CASE("The default entry point counts when none was asked for, or a missing one") {
        Game game;
        Game::EnterHouse();
        WarningLog log;
        CHECK(Game::FindPointX() == 2.0f);
        CHECK(log.Warnings.empty());

        Game::EnterHouse(Str::Window);
        CHECK(Game::FindPointX() == 2.0f);
        CHECK(Game::FindPointX() == 2.0f);
        CHECK(log.Warnings.size() == 1);

        CHECK(Scenes::Switch(Str::Town, { .EntryPoint = Str::Window }));
        Scenes::ApplySwitch();
        CHECK_FALSE(Scenes::GetEntryPoint());
        CHECK(log.Warnings.size() == 2);
    }

    TEST_CASE("Of two defaults, or two with one name, one counts, with a warning") {
        Game game([](Scene& scene) {
            AddPoint(scene, Str::BackDoor, 1.0f, true);
            AddPoint(scene, Str::FrontDoor, 2.0f, true);

            Entity inFrame = scene.CreateEntity(Str::Window);
            inFrame.AddComponent<EntryPointComponent>();
            inFrame.SetParent(scene.CreateEntity(Str::Frame));
            AddPoint(scene, Str::Window, 3.0f);
        });

        Game::EnterHouse();
        WarningLog log;
        CHECK(Game::FindPointX() == 1.0f);
        CHECK(log.Warnings.size() == 1);

        Game::EnterHouse(Str::Window);
        CHECK(Game::FindPointX() == 0.0f);
        CHECK(log.Warnings.size() == 2);
    }

    TEST_CASE("An entry point is found where it is in the world, and is in the scene's file") {
        Game game([](Scene& scene) {
            Entity frame = scene.CreateEntity(Str::Frame);
            frame.GetComponent<TransformComponent>().Translation.X = 10.0f;

            AddPoint(scene, Str::Window, 1.0f, true);
            Entity(*scene.GetView<EntryPointComponent>().begin(), &scene).SetParent(frame);
        });

        Game::EnterHouse();
        CHECK(Scenes::GetEntryPoint().GetWorldTransform().Translation.X == 11.0f);

        ComponentTypes::RegisterEngineTypes();
        SceneAsset file;
        file.CopyFrom(*Scenes::GetCurrent());
        Ref<Scene> loaded = file.CreateScene();
        auto points = loaded->GetView<EntryPointComponent>();
        REQUIRE(points.size() == 1);
        CHECK(points.get<EntryPointComponent>(*points.begin()).IsDefault);
    }
}
