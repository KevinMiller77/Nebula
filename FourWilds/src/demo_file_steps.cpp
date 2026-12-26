#include <demo.h>

#include <algorithm>
#include <iterator>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Broken[]   = "13. Broken files";
        constexpr char Many[]     = "14. A lot of it";
        constexpr char Restarts[] = "15. Really closing the game";
    }

    Str( Pile   );
    Str( Points );

    static constexpr float QuickSeconds = 1.0f;
    static constexpr float ReadSeconds = 3.0f;
    static constexpr int PileSize = 1000;
    static constexpr uint32_t DamagedFiles = 100;
    static constexpr uint32_t Rounds = 25;

    static const std::string GateHits = "Left: 2";

    static Variables& GetValues() {
        return Storage::Get(Lifetime::Playthrough).GetValues();
    }

    void Director::Restart(const Words& words, const std::function<void()>& before) {
        Say(words, ReadSeconds);
        m_Steps.push_back({ words, [this, before] {
            before();
            CloseAndStartAgain(GetProgressAfterThis());
        }, [](float ts) { return false; } });
    }

    // A component beside the hits of the gate
    static std::string AddJetpack(const std::string& save) {
        const size_t hits = save.rfind('\n', save.rfind('\n', save.find(GateHits)) - 1) + 1;
        const std::string indent(save.find_first_not_of(' ', hits) - hits, ' ');

        return std::string(save).insert(hits, indent + "Jetpack:\n" + indent + "  Fuel: 7\n");
    }

    void Director::WriteBrokenFiles() {
        SaveAndLoad(Titles::Broken, "a good save to break");
        Do({ Titles::Broken, "Now this file gets broken in many ways. Each time the game must say no, and go on as if nothing was.", "Saves::Load( \"Demo\" );   // false" }, ReadSeconds, [this] { m_GoodSave = ReadSave(Str::Demo); });

        struct BrokenFile {
            std::string What;
            std::function<std::string(const std::string&)> Break;
        };

        const BrokenFile files[] = {
            { "an empty file",            [](const std::string& good) { return std::string(); } },
            { "words",                    [](const std::string& good) { return std::string("This is my diary."); } },
            { "a picture, not a save",    [](const std::string& good) { return std::string("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16); } },
            { "cut off in a list",        [](const std::string& good) { return good.substr(0, good.find('[') + 2); } },
            { "without its number",       [](const std::string& good) { return Replace(good, "Save: 1", "Safe: 1"); } },
            { "from a newer engine",      [](const std::string& good) { return Replace(good, "Save: 1", "Save: 99"); } },
            { "a scene that isn't there", [](const std::string& good) { return Replace(good, "Scene: Cave", "Scene: Moon"); } },
            { "a profile, not a game",    [](const std::string& good) { return Replace(good, "Storage: Playthrough", "Storage: Profile"); } },
            { "a list, not scenes",       [](const std::string& good) { return Replace(good, "\nScenes:", "\nScenes: [1, 2]\nOther:"); } }
        };

        for (const BrokenFile& file : files) {
            Check({ Titles::Broken, "The file is now: " + file.What + ".", "Saves::Load( \"Demo\" );   // false" }, QuickSeconds, "Refused: " + file.What, [this, file] {
                m_IsFriendStill = true;
                const std::vector<std::string> before = DescribeKeptThings();
                OverwriteSave(Str::Demo, file.Break(m_GoodSave));
                const bool isRefused = !Saves::Load(Str::Demo);
                return isRefused && IsSame(before, DescribeKeptThings());
            });
        }

        Check({ Titles::Broken, "A save that isn't there, and names that no file can have.", "Saves::Load( \"a/b\" );   // false" }, ReadSeconds, "Refused: bad names", [] {
            const char* names[] = { "Nowhere", "", "../up", "a/b", "con", "what?" };
            return std::none_of(std::begin(names), std::end(names), [](const char* name) { return Saves::Load(name); });
        });

        m_Steps.push_back({ { Titles::Broken, "The file is broken, and the game saves there. The broken one must be kept.", "Demo.save  ->  Demo.save.old" }, [this] {
            OverwriteSave(Str::Demo, "broken");
            Saves::Load(Str::Demo);
            AskToSave(Str::Demo);
        }, [this](float ts) { return m_Saves.contains(Str::Demo); }, ReadSeconds });
        Check({ Titles::Broken, "Both files are there: the new save, and the broken one.", "" }, ReadSeconds, "Broken save is kept as .old", [] { return ReadKeptSave(Str::Demo) == "broken" && ReadSave(Str::Demo).starts_with("Save: 1"); });

        m_Steps.push_back({ { Titles::Broken, "Only one value is broken: the gate's hits are \"lots\". The rest must load.", "Left: lots" }, [this] {
            OverwriteSave(Str::Demo, Replace(m_GoodSave, GateHits, "Left: lots"));
            AskToLoad(Str::Demo);
        }, [this](float ts) { return HasLoaded(); }, ReadSeconds });
        Check({ Titles::Broken, "The gate has no hits, as it was built. All else is there.", "" }, ReadSeconds, "One broken value, the rest loads", [this] {
            const std::string hits = " hits 2";
            std::vector<std::string> wanted = m_Before;
            for (std::string& thing : wanted) {
                if (const size_t place = thing.find(hits); place != std::string::npos)
                    thing.erase(place, hits.size());
            }

            return IsSame(wanted, DescribeKeptThings());
        });

        m_Steps.push_back({ { Titles::Broken, "The save has a component that this game doesn't know. It must not get lost.", "Jetpack: { Fuel: 7 }" }, [this] {
            OverwriteSave(Str::Demo, AddJetpack(m_GoodSave));
            AskToLoad(Str::Demo);
        }, [this](float ts) { return HasLoaded(); }, ReadSeconds });
        Save({ Titles::Broken, "The game saves again...", "Saves::Write( \"Again\" );" }, Str::Again);
        Check({ Titles::Broken, "...and the unknown component is still in the file.", "" }, ReadSeconds, "Unknown component is kept", [] { return ReadSave(Str::Again).find("Fuel: 7") != std::string::npos; });

        m_Steps.push_back({ { Titles::Broken, "100 files, each damaged at random. Whatever is in them, the game must not crash.", "Saves::Load( damaged );" }, [this] {
            Scenes::SetTransition(nullptr);
            m_Round = 0;
        }, [this](float ts) {
            if (!HasLoaded())
                return false;
            if (m_Round == DamagedFiles)
                return true;

            OverwriteSave(Str::Old, DamageRandomly(m_GoodSave, m_Round++));
            AskToLoad(Str::Old);
            return false;
        }, ReadSeconds });
        m_Steps.push_back({ { Titles::Broken, "Now the good one again.", "Saves::Load( \"Demo\" );" }, [this] {
            OverwriteSave(Str::Demo, m_GoodSave);
            AskToLoad(Str::Demo);
        }, [this](float ts) { return HasLoaded(); }, ReadSeconds });
        Check({ Titles::Broken, "All is as it was, after 100 damaged files.", "" }, ReadSeconds, "Good after 100 damaged files", [this] { return IsSame(m_Before, DescribeKeptThings()); });
    }

    void Director::WriteManyThings() {
        m_Steps.push_back({ { Titles::Many, "Save and load 25 times in a row. Nothing may creep, not even a bit.", "Saves::Write( \"Demo\" );  Saves::Load( \"Demo\" );   // 25 times" }, [this] {
            m_Round = 0;
            m_GoodSave.clear();
            m_Before = DescribeKeptThings();
            AskToSave(Str::Demo);
        }, [this](float ts) {
            if (!HasLoaded() || !m_Saves.contains(Str::Demo))
                return false;
            if (m_GoodSave.empty())
                m_GoodSave = ReadSave(Str::Demo);
            if (m_Round++ == Rounds)
                return true;

            AskToLoad(Str::Demo);
            AskToSave(Str::Demo);
            return false;
        } });
        Check({ Titles::Many, "The last file is the same as the first.", "" }, ReadSeconds, "25 rounds: still the same", [this] { return IsSame(m_Before, DescribeKeptThings()) && ReadSave(Str::Demo) == m_GoodSave; });

        Do({ Titles::Many, "1000 potions, all called Pile. Some are turned, some are in others.", "scene.CreateEntity( \"Pile\" );   // 1000 times" }, ReadSeconds, [] {
            Entity last;
            for (int i = 0; i < PileSize; i++) {
                Entity potion = AddKept(Str::Pile, i % 2 == 0 ? SpriteNames::RedPotion : SpriteNames::BluePotion, { 1.0f + 0.36f * (i % 50), 2.4f + 0.36f * (i / 50) });
                potion.GetComponent<TransformComponent>().Rotation.Z = i % 3 == 0 ? 0.5f : 0.0f;
                if (i % 10 == 9) {
                    potion.SetParent(last);
                    Place(potion, { 0.3f, 0.3f });
                }

                last = potion;
            }
        });
        SaveAndLoad(Titles::Many, "1000 things");

        Do({ Titles::Many, "All of them go again.", "" }, QuickSeconds, [] {
            for (Entity thing : FindKept()) {
                if (thing.IsValid() && thing.GetName().starts_with(Str::Pile))
                    Scenes::GetCurrent()->RemoveEntity(thing);
            }
        });
        SaveAndLoad(Titles::Many, "1000 things gone");
        Check({ Titles::Many, "Not one of them came back.", "" }, ReadSeconds, "None of the 1000 came back", [] {
            const std::vector<Entity> things = FindKept();
            return std::none_of(things.begin(), things.end(), [](Entity thing) { return thing.GetName().starts_with(Str::Pile); }) && ReadSave(Str::Demo).find(Str::Pile) == std::string::npos;
        });
        Do({ Titles::Many, "That was a lot.", "" }, 0.0f, UseFade);
    }

    void Director::WriteRestarts() {
        Restart({ Titles::Restarts, "The game saves, and then it closes. It opens again by itself in a moment.", "project.StartSave = \"Demo\";" }, [this] {
            GetValues().Set(Str::Points, 10);
            AskToSave(Str::Demo);
        });
        Save({ Titles::Restarts, "This is a new start of the program. It went on where it was.", "project.StartSave = \"Demo\";" }, Str::Again);
        Check({ Titles::Restarts, "The new program saved again. It must be the same file.", "" }, ReadSeconds, "Closed and opened: the same game", [] {
            return Scenes::GetCurrentName() == Str::Cave && Scenes::GetEntry().Reason == EntryReason::Load && GetValues().Get(Str::Points, 0) == 10 && IsSameSave(Str::Demo, Str::Again);
        });

        Restart({ Titles::Restarts, "Now it closes in the middle of a load, and asks for a save on the way out.", "Saves::Load( \"Demo\" );   // and close" }, [this] {
            GetValues().Set(Str::Points, 99);
            WreckScene();
            AskToLoad(Str::Demo);
            AskToSave(Str::Demo);
        });
        Save({ Titles::Restarts, "The wrecked game must not have replaced the save.", "" }, Str::Again);
        Check({ Titles::Restarts, "It didn't. The good save is still there.", "" }, ReadSeconds, "Closed in mid load: save is safe", [] { return GetValues().Get(Str::Points, 0) == 10 && IsSameSave(Str::Demo, Str::Again); });

        const Words crash = { Titles::Restarts, "Now everything is wrecked, and the game crashes. It gets no time to tidy up.", "std::_Exit( 1 );" };
        Say(crash, ReadSeconds);
        Do(crash, 0.0f, [this] {
            WreckScene();
            GetValues().Set(Str::Points, 99);
            CrashAndStartAgain(GetProgressAfterThis());
        });
        Save({ Titles::Restarts, "It crashed, and is back.", "" }, Str::Again);
        Check({ Titles::Restarts, "It goes on from the last save.", "" }, ReadSeconds, "After a crash: the last save", [] { return GetValues().Get(Str::Points, 0) == 10 && IsSameSave(Str::Demo, Str::Again); });

        Restart({ Titles::Restarts, "Last one: the save is broken, and the game starts with it.", "\"broken at the start\"  ->  Demo.save" }, [] { OverwriteSave(Str::Demo, "broken at the start"); });
        Check({ Titles::Restarts, "A new game began in the field, because the save can't be read.", "" }, ReadSeconds, "Broken start save: a new game", [] {
            return Scenes::GetCurrentName() == Str::Field && Scenes::GetEntry().Reason == EntryReason::Start && FindPersistent(Str::Chest) && FindPersistent(Str::Key);
        });
        Save({ Titles::Restarts, "The new game saves in the same place.", "Saves::Write( \"Demo\" );" }, Str::Demo);
        Check({ Titles::Restarts, "The broken file is kept beside it.", "Demo.save.old" }, ReadSeconds, "Its broken file is kept as .old", [] { return ReadKeptSave(Str::Demo) == "broken at the start" && ReadSave(Str::Demo).starts_with("Save: 1"); });
    }
}
