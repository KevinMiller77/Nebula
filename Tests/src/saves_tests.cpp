#include <doctest/doctest.h>

#include <string>
#include <vector>

#include <Thane.h>
#include <Utils/FileIO.h>

#include "error_log.h"
#include "temp_folder.h"

using namespace Thane;

namespace {
    Str( Track  );
    Str( Garage );
    Str( Cave   );

    Str( Car    );
    Str( Cone   );

    Str( Points );

    Str( Slot1  );
    Str( Slot2  );

    constexpr char s_Slot1File[] = "Slot1.save";
    constexpr char s_Slot2File[] = "Slot2.save";
    constexpr char s_KeptFile[]  = "Slot1.save.old";
    constexpr char s_CaveFile[]  = "Cave.thicket";

    const std::string s_Good     = "Save: 1\nStorage: Playthrough\n";

    void BuildTrack(Scene& scene) {
        scene.CreateEntity(Str::Car).AddComponent<PersistentComponent>(Str::Car, Reach::EveryScene);
        scene.CreateEntity(Str::Cone).AddComponent<PersistentComponent>(Str::Cone);
    }

    class SaveLog : public EventListener<SaveFinished> {
    public:
        std::vector<std::string> Worked, Failed;

    protected:
        void OnEvent(const SaveFinished& finished) override { (finished.Worked ? Worked : Failed).push_back(finished.Slot); }
    };

    class SaveOnEntry : public EventListener<SceneEntered> {
    protected:
        void OnEvent(const SceneEntered& entered) override { Saves::Write(Str::Slot1); }
    };

    class SaveAgain : public EventListener<SaveFinished> {
    protected:
        void OnEvent(const SaveFinished& finished) override {
            if (finished.Slot == Str::Slot1)
                Saves::Write(Str::Slot2);
        }
    };

    struct Game {
        Game() {
            ComponentTypes::RegisterEngineTypes();
            Open();
        }

        ~Game() { Close(); }

        void Open(const std::string& startSave = "") {
            Use();
            Saves::Start(startSave);
            Scenes::Start();
        }

        void Use() const {
            Scenes::Use({ { Str::Track, BuildTrack }, { Str::Garage, [](Scene&) {} } }, Scenes::GetID(Str::Track));
            Saves::Use(Folder.Path());
        }

        static void Close() {
            Saves::Shutdown();
            Scenes::Shutdown();
            Storage::Shutdown();
        }

        static void EndFrame(float ts = 0.0f) {
            Scenes::OnUpdate(ts);
            Saves::ApplyRequests();
            Scenes::ApplySwitch();
        }

        static Ref<FadeTransition> MakeFade() {
            auto fade = CreateRef<FadeTransition>();
            fade->OutSeconds = fade->InSeconds = 1.0f;
            return fade;
        }

        void SaveText(const std::string& text) const { REQUIRE(SaveFile(Folder / s_Slot1File, text)); }

        std::string GetText(const std::string& file = s_Slot1File) const {
            std::string text;
            REQUIRE(LoadFile(Folder / file, text));
            return text;
        }

        bool Has(const std::string& text, const std::string& file = s_Slot1File) const { return GetText(file).find(text) != std::string::npos; }

        static float& GetPlace(const std::string& name) { return Scenes::GetCurrent()->FindPersistent(name).GetComponent<TransformComponent>().Translation.X; }
        static void SetPoints(int points) { Storage::Get(Lifetime::Playthrough).GetValues().Set(Str::Points, points); }
        static int GetPoints() { return Storage::Get(Lifetime::Playthrough).GetValues().Get(Str::Points, 0); }

        TempFolder Folder;
    };
}

TEST_SUITE("Saves") {
    TEST_CASE("A game that is closed and started again goes on where it was") {
        Game game;
        Game::GetPlace(Str::Cone) = 2.0f;
        Scenes::Switch(Str::Garage);
        Game::EndFrame();
        Game::GetPlace(Str::Car) = 7.0f;
        Game::SetPoints(10);
        CHECK(Saves::Write(Str::Slot1));
        Game::Close();

        game.Open(Str::Slot1);
        CHECK(Scenes::GetCurrentName() == Str::Garage);
        CHECK(Scenes::GetEntry().Reason == EntryReason::Load);
        CHECK(Game::GetPoints() == 10);
        CHECK(Game::GetPlace(Str::Car) == 7.0f);

        Scenes::Switch(Str::Track);
        Game::EndFrame();
        CHECK(Game::GetPlace(Str::Cone) == 2.0f);
    }

    TEST_CASE("What was removed stays away, and what came along isn't there twice, after a new start") {
        Game game;
        Scenes::GetCurrent()->RemoveEntity(Scenes::GetCurrent()->FindPersistent(Str::Cone));
        Scenes::Switch(Str::Garage);
        Game::EndFrame();
        Saves::Write(Str::Slot1);
        Game::Close();

        game.Open(Str::Slot1);
        Scenes::Switch(Str::Track);
        Game::EndFrame();
        CHECK_FALSE(Scenes::GetCurrent()->FindPersistent(Str::Cone));
        CHECK(Scenes::GetCurrent()->FindPersistent(Str::Car));
        CHECK(Scenes::GetCurrent()->GetView<PersistentComponent>().size() == 1);
    }

    TEST_CASE("With a start save that can't be loaded the start scene is entered, and the file is kept when the game writes") {
        struct BrokenSave {
            std::string Text, Problem;
        };

        const BrokenSave broken[] = {
            { "",                                      "it isn't a save" },
            { "[unfinished",                           "Slot1 isn't loaded" },
            { "words",                                 "it isn't a save" },
            { "Storage: Playthrough\n",                "it isn't a save" },
            { "Save: 2\nStorage: Playthrough\n",       "newer version of Thane" },
            { "Save: 1\nStorage: Profile\n",           "it isn't the save of a playthrough" },
            { s_Good + "Values: 5\n",                  "snapshot is broken" },
            { s_Good + "Entry: {Scene: Moon}\n",       "its scene can't be loaded: Moon" }
        };

        Game game;
        for (const BrokenSave& save : broken) {
            CAPTURE(save.Text);
            Game::Close();
            game.SaveText(save.Text);

            ErrorLog log;
            game.Open(Str::Slot1);
            std::string errors;
            for (const std::string& error : log.Errors)
                errors += error;
            CHECK(errors.find(save.Problem) != std::string::npos);
            CHECK(Scenes::GetCurrentName() == Str::Track);
            CHECK(Scenes::GetEntry().Reason == EntryReason::Start);

            Game::SetPoints(5);
            CHECK_FALSE(Saves::Load(Str::Slot1));
            Game::EndFrame();
            CHECK(Game::GetPoints() == 5);
            CHECK(game.GetText() == save.Text);

            for (int time = 0; time < 2; time++) {
                Saves::Write(Str::Slot1);
                Game::EndFrame();
                CHECK(game.Has("Points: 5"));
                CHECK(game.GetText(s_KeptFile) == save.Text);
            }
        }
    }

    TEST_CASE("A start save that isn't there is no error, and one without a folder is") {
        Game game;
        Game::Close();
        ErrorLog log;
        game.Open(Str::Slot2);
        CHECK(Scenes::GetCurrentName() == Str::Track);
        CHECK(log.Errors.empty());

        Saves::Use({});
        Saves::Start(Str::Slot1);
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A refused save isn't written over when it can't be kept") {
        Game game;
        SaveLog heard;
        game.SaveText("words");
        std::filesystem::create_directories(game.Folder / s_KeptFile / "taken");
        CHECK_FALSE(Saves::Load(Str::Slot1));
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        CHECK(heard.Failed == std::vector<std::string> { Str::Slot1 });
        CHECK(game.GetText() == "words");
    }

    TEST_CASE("A save whose scene has a broken file is refused, and the game that runs goes on") {
        Game game;
        TempFolder project;
        AssetTypes::Register<SceneAsset>();
        REQUIRE(AssetManager::Open(project.Path(), "raw"));
        auto cave = CreateRef<SceneAsset>();
        cave->SetCodeName(Str::Cave);
        REQUIRE(AssetManager::Save(cave, s_CaveFile));
        cave = nullptr;

        const std::string text = s_Good + "Entry: {Scene: Cave}\n";
        game.SaveText(text);
        CHECK(Saves::Load(Str::Slot1));
        Game::EndFrame();
        CHECK(Scenes::GetCurrentName() == Str::Cave);

        Scenes::Switch(Str::Track);
        Game::EndFrame();
        REQUIRE(SaveFile(project / "assets" / s_CaveFile, "just words"));
        CHECK_FALSE(Saves::Load(Str::Slot1));
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        CHECK(Scenes::GetCurrentName() == Str::Track);
        CHECK(game.GetText(s_KeptFile) == text);

        AssetManager::Open(project / "missing", "raw");
    }

    TEST_CASE("What the game asks for before it starts comes before the start save") {
        Game game;
        Game::SetPoints(1);
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        Game::SetPoints(2);
        Saves::Write(Str::Slot2);
        Game::EndFrame();

        for (bool isSave : { true, false }) {
            CAPTURE(isSave);
            Game::Close();
            game.Use();
            CHECK((isSave ? Saves::Load(Str::Slot2) : Scenes::Switch(Str::Garage)));
            Saves::Start(Str::Slot1);
            Scenes::Start();
            CHECK(Game::GetPoints() == (isSave ? 2 : 0));
            CHECK(Scenes::GetCurrentName() == (isSave ? Str::Track : Str::Garage));
            Game::EndFrame();
            CHECK_FALSE(Scenes::IsSwitching());
        }
    }

    TEST_CASE("A save waits for the end of the frame, and is written once") {
        Game game;
        SaveLog heard;
        Saves::Write(Str::Slot1);
        Saves::Write(Str::Slot1);
        Game::SetPoints(10);
        CHECK(game.Folder.FileCount() == 0);
        CHECK(Saves::Exists(Str::Slot1));

        Game::EndFrame();
        CHECK(game.Has("Points: 10"));
        CHECK(heard.Worked == std::vector<std::string> { Str::Slot1 });
    }

    TEST_CASE("Requests in one frame count in their order") {
        Game game;
        Game::SetPoints(1);
        Saves::Write(Str::Slot1);
        Saves::Remove(Str::Slot1);
        CHECK_FALSE(Saves::Exists(Str::Slot1));
        Game::EndFrame();
        CHECK(game.Folder.FileCount() == 0);

        Saves::Write(Str::Slot1);
        CHECK(Saves::Load(Str::Slot1));
        Saves::Write(Str::Slot2);
        Game::EndFrame();
        CHECK(Scenes::GetEntry().Reason == EntryReason::Load);
        CHECK(Game::GetPoints() == 1);
        CHECK_FALSE(std::filesystem::exists(game.Folder / s_Slot2File));

        Game::SetPoints(3);
        Game::EndFrame();
        CHECK(game.Has("Points: 3", s_Slot2File));

        Saves::Remove(Str::Slot1);
        ErrorLog log;
        CHECK_FALSE(Saves::Load(Str::Slot1));
        CHECK(log.Errors.size() == 1);
    }

    TEST_CASE("A save that is asked for before a switch holds the scene that is left") {
        for (const Ref<FadeTransition>& fade : { Ref<FadeTransition>(), Game::MakeFade() }) {
            CAPTURE((bool)fade);
            Game game;
            Saves::Write(Str::Slot1);
            Scenes::Switch(Str::Garage, { .Transition = fade });
            Saves::Write(Str::Slot2);
            Game::EndFrame();
            CHECK(game.Has("Scene: Track"));

            for (int frame = 0; frame < 3; frame++)
                Game::EndFrame(1.0f);
            CHECK(game.Has("Scene: Track"));
            CHECK(game.Has("Scene: Garage", s_Slot2File));
        }
    }

    TEST_CASE("During a switch a save waits for the new scene") {
        Game game;
        Scenes::Switch(Str::Garage, { .Transition = Game::MakeFade() });
        Game::EndFrame();
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        CHECK(game.Folder.FileCount() == 0);

        for (int frame = 0; frame < 3; frame++)
            Game::EndFrame(1.0f);
        CHECK(game.Has("Scene: Garage"));
    }

    TEST_CASE("A save while the new scene is uncovered doesn't wait, also with another switch after it") {
        Game game;
        Scenes::Switch(Str::Garage, { .Transition = Game::MakeFade() });
        Game::EndFrame();
        Game::EndFrame(1.0f);
        Game::EndFrame(0.5f);

        Saves::Write(Str::Slot1);
        CHECK(Scenes::Switch(Str::Track));
        Game::EndFrame();
        CHECK(game.Has("Scene: Garage"));
        CHECK(Scenes::GetCurrentName() == Str::Track);
    }

    TEST_CASE("Who hears that a save is finished can ask for the next one") {
        Game game;
        SaveAgain again;
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        CHECK(game.Folder.FileCount() == 1);

        Game::EndFrame();
        CHECK(game.Has("Scene: Track", s_Slot2File));
    }

    TEST_CASE("Closing during a load writes nothing over the save") {
        Game game;
        Game::SetPoints(10);
        Saves::Write(Str::Slot1);
        Game::EndFrame();

        for (bool isApplied : { false, true }) {
            CAPTURE(isApplied);
            SaveLog heard;
            Game::SetPoints(99);
            CHECK(Saves::Load(Str::Slot1));
            if (isApplied)
                Saves::ApplyRequests();

            Saves::Write(Str::Slot1);
            Game::Close();
            CHECK(heard.Failed == std::vector<std::string> { Str::Slot1 });
            CHECK(game.Has("Points: 10"));

            game.Open();
        }
    }

    TEST_CASE("Closing while a load covers the picture writes nothing over the save") {
        Game game;
        Game::SetPoints(10);
        Saves::Write(Str::Slot1);
        Game::EndFrame();

        Game::SetPoints(99);
        CHECK(Saves::Load(Str::Slot1, Game::MakeFade()));
        Game::EndFrame();
        Game::EndFrame(0.5f);
        CHECK(Game::GetPoints() == 99);

        Saves::Write(Str::Slot1);
        Game::Close();
        CHECK(game.Has("Points: 10"));
    }

    TEST_CASE("Closing during a switch after a load still saves") {
        Game game;
        Saves::Write(Str::Slot1);
        Saves::Load(Str::Slot1);
        Game::EndFrame();
        Game::EndFrame();

        Game::SetPoints(20);
        Scenes::Switch(Str::Garage);
        Saves::Write(Str::Slot1);
        Game::Close();
        CHECK(game.Has("Points: 20"));
    }

    TEST_CASE("Starting over leaves nothing of the old game, also not what changes during a fade") {
        for (const Ref<FadeTransition>& fade : { Ref<FadeTransition>(), Game::MakeFade() }) {
            CAPTURE((bool)fade);
            Game game;
            SaveOnEntry autosave;
            Game::SetPoints(10);
            Game::GetPlace(Str::Cone) = 2.0f;
            Storage::Get(Lifetime::Run).GetValues().Set(Str::Points, 7);
            Scenes::Switch(Str::Garage);
            Game::EndFrame();

            Saves::Write(Str::Slot1);
            CHECK(Scenes::StartOver(fade));
            Game::EndFrame();
            CHECK(game.Has("Points: 10"));

            if (fade) {
                Game::SetPoints(99);
                Game::EndFrame(1.0f);
            }

            CHECK(Scenes::GetCurrentName() == Str::Track);
            CHECK(Scenes::GetEntry().Reason == EntryReason::Start);
            CHECK(Scenes::GetEntry().From.empty());
            CHECK(Game::GetPoints() == 0);
            CHECK(Game::GetPlace(Str::Cone) == 0.0f);
            CHECK(Storage::Get(Lifetime::Run).GetValues().Get(Str::Points, 0) == 7);

            Game::EndFrame();
            CHECK_FALSE(game.Has("Points"));
        }
    }

    TEST_CASE("Closing while the old game fades out keeps its save") {
        Game game;
        Game::SetPoints(10);
        Saves::Write(Str::Slot1);
        Game::EndFrame();

        CHECK(Scenes::StartOver(Game::MakeFade()));
        Game::EndFrame();
        Game::SetPoints(99);
        Saves::Write(Str::Slot1);
        Game::Close();
        CHECK(game.Has("Points: 10"));
    }

    TEST_CASE("A switch can begin a new playthrough, as from a title") {
        Game game;
        Scenes::Switch(Str::Garage);
        Game::EndFrame();
        Game::SetPoints(10);

        CHECK(Scenes::Switch(Str::Track, { .Values = { { Str::Points, 3 } }, .Transition = Game::MakeFade(), .NewPlaythrough = true }));
        Game::EndFrame();
        CHECK(Game::GetPoints() == 10);

        Game::EndFrame(1.0f);
        CHECK(Game::GetPoints() == 0);
        CHECK(Scenes::GetEntry().Reason == EntryReason::Switch);
        CHECK(Scenes::GetEntry().From == Str::Garage);
        CHECK(Scenes::GetEntry().Values.Get(Str::Points, 0) == 3);
    }

    TEST_CASE("A save without a scene enters the current one again, and what changes there is stored") {
        Game game;
        Game::GetPlace(Str::Cone) = 9.0f;
        game.SaveText(s_Good + "Values: {Points: 4}\n");
        CHECK(Saves::Load(Str::Slot1));
        Game::EndFrame();
        CHECK(Game::GetPoints() == 4);
        CHECK(Scenes::GetCurrentName() == Str::Track);
        CHECK(Game::GetPlace(Str::Cone) == 0.0f);

        Game::GetPlace(Str::Cone) = 2.0f;
        Saves::Write(Str::Slot1);
        Game::Close();
        game.Open(Str::Slot1);
        CHECK(Game::GetPlace(Str::Cone) == 2.0f);
        CHECK(Game::GetPoints() == 4);
    }

    TEST_CASE("A save that can't be written says so, and names no file can have are refused") {
        Game game;
        SaveLog heard;
        ErrorLog log;
        std::filesystem::create_directories(game.Folder / s_Slot1File / "taken");
        Saves::Write(Str::Slot1);
        Game::EndFrame();
        CHECK(heard.Failed == std::vector<std::string> { Str::Slot1 });

        log.Errors.clear();
        CHECK_FALSE(Saves::Write("a/b"));
        CHECK_FALSE(Saves::Load("a/b"));
        CHECK_FALSE(Saves::Remove("../Slot1"));
        CHECK_FALSE(Saves::Exists("a/b"));

        Saves::Use({});
        CHECK_FALSE(Saves::Write(Str::Slot1));
        CHECK(log.Errors.size() == 4);
    }
}
