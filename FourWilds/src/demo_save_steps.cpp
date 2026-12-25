#include <demo.h>

#include <algorithm>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Odd[]     = "9. Odd things";
        constexpr char Box[]     = "10. A thing in a thing in a hand";
        constexpr char Changes[] = "11. Odd changes";
        constexpr char Moments[] = "12. Bad moments to save and load";
    }

    Str( Coin   );
    Str( Box    );
    Str( Jewel  );
    Str( Points );

    static constexpr float QuickSeconds = 1.0f;
    static constexpr float ReadSeconds = 3.0f;
    static constexpr uint32_t FrameInFade = 10;

    static const Words EndOfFade = { Titles::Moments, "The last fade has to end first.", "" };

    static const Vec2f FirstPlace = { 13.0f, 9.0f };
    static const Vec2f SecondPlace = { 6.0f, 3.2f };

    static Variables& GetValues() {
        return Storage::Get(Lifetime::Playthrough).GetValues();
    }

    static void RemoveFromScene(Entity entity) {
        Scenes::GetCurrent()->RemoveEntity(entity);
    }

    static bool IsAt(Entity entity, const Vec2f& place) {
        return entity && (GetPlace(entity) - place).Magnitude() < 0.01f;
    }

    Progress Director::GetProgressAfterThis() const {
        const size_t yes = std::count_if(m_Proofs.begin(), m_Proofs.end(), [](const Proof& proof) { return proof.IsTrue; });
        return { m_Current + 1, m_Earlier.Yes + yes, m_Earlier.No + m_Proofs.size() - yes };
    }

    void Director::AskToSave(const std::string& slot) {
        m_Saves.erase(slot);
        Saves::Write(slot);
    }

    void Director::AskToLoad(const std::string& slot) {
        m_Loads += Saves::Load(slot) ? 1 : 0;
    }

    void Director::Save(const Words& words, const std::string& slot) {
        m_Steps.push_back({ words, [this, slot] { AskToSave(slot); }, [this, slot](float ts) { return m_Saves.contains(slot); }, QuickSeconds });
    }

    void Director::Load(const Words& words, const std::string& slot) {
        m_Steps.push_back({ words, [this, slot] { AskToLoad(slot); }, [this](float ts) { return HasLoaded(); }, 0.0f });
    }

    void Director::SaveAndLoad(const std::string& title, const std::string& what) {
        const Words saving = { title, "SAVE.  " + what, "Saves::Write( \"Demo\" );" };
        const Words comparing = { title, "COMPARE.  All must be as before, and saving again must give the same file.", "" };

        Do(saving, 0.0f, [this] {
            m_IsFriendStill = true;
            m_Before = DescribeKeptThings();
        });
        Save(saving, Str::Demo);
        Do({ title, "WRECK.  Things are removed, moved and turned, and junk is added.", "" }, QuickSeconds, WreckScene);
        Load({ title, "LOAD.  " + what, "Saves::Load( \"Demo\" );" }, Str::Demo);
        Save(comparing, Str::Again);
        Check(comparing, QuickSeconds, "Loaded: " + what, [this] {
            m_IsFriendStill = false;
            const bool isSame = IsSame(m_Before, DescribeKeptThings()), isSameSave = IsSameSave(Str::Demo, Str::Again);
            return isSame && isSameSave;
        });
    }

    void Director::WriteSaveSteps() {
        WriteOddThings();
        WriteBoxInBox();
        WriteOddChanges();
        WriteBadMoments();
        WriteBrokenFiles();
        WriteManyThings();
        WriteRestarts();
    }

    void Director::WriteOddThings() {
        Do({ Titles::Odd, "Three coins are made while playing. All three are called Coin.", "scene.CreateEntity( \"Coin\" );" }, ReadSeconds, [] {
            for (float x : { 5.0f, 7.0f, 9.0f })
                AddKept(Str::Coin, SpriteNames::RedPotion, { x, 4.0f });
        });
        SaveAndLoad(Titles::Odd, "three with one name");

        Do({ Titles::Odd, "The one in the middle is taken.", "scene.RemoveEntity( coin );" }, ReadSeconds, [] {
            for (Entity thing : FindKept()) {
                if (IsAt(thing, { 7.0f, 4.0f }))
                    RemoveFromScene(thing);
            }
        });
        SaveAndLoad(Titles::Odd, "the middle one is gone");

        Do({ Titles::Odd, "A new Coin is made.", "scene.CreateEntity( \"Coin\" );" }, ReadSeconds, [] { AddKept(Str::Coin, SpriteNames::BluePotion, { 11.0f, 4.0f }); });
        SaveAndLoad(Titles::Odd, "a new one with that name");

        Do({ Titles::Odd, "The cave's key is destroyed, and the game makes a new one that is also called Key.", "scene.CreateEntity( \"Key\" );" }, ReadSeconds, [this] {
            m_CarriedKeyID = GetIDText(FindPersistent(Str::Key));
            RemoveFromScene(FindPersistent(Str::Key));
            AddKept(Str::Key, Str::Key, { 8.0f, 8.0f });
        });
        SaveAndLoad(Titles::Odd, "a key that was made again");
        Check({ Titles::Odd, "One key, not two. It is the new one.", "" }, ReadSeconds, "One key, and it is the new one", [this] {
            Entity key = FindByName(Str::Key);
            return CountCalled(Str::Key) == 1 && IsAt(key, { 8.0f, 8.0f }) && GetIDText(key) != m_CarriedKeyID;
        });
    }

    void Director::WriteBoxInBox() {
        Do({ Titles::Box, "A box is made. The key goes into it, and a jewel that nobody asked to keep.", "key.SetParent( box );" }, ReadSeconds, [] {
            Entity box = AddKept(Str::Box, SpriteNames::OpenChest, { 12.0f, 7.0f });
            PutInto(FindByName(Str::Key), box, InChestPlace);
            PutInto(AddThing(*Scenes::GetCurrent(), Str::Jewel, SpriteNames::BluePotion, {}), box, { 0.4f, 0.3f });
        });
        SaveAndLoad(Titles::Box, "a key in a box");

        Do({ Titles::Box, "The hero picks up the box, with all that is in it.", "box.SetParent( hero );" }, ReadSeconds, [] { PutInto(FindPersistent(Str::Box), FindPersistent(Str::Hero), CarriedPlace); });
        SaveAndLoad(Titles::Box, "a key in a box in a hand");

        Travel({ Titles::Box, "All of it goes to the field." }, Str::Field);
        SaveAndLoad(Titles::Box, "the box in another scene");
        Check({ Titles::Box, "The key is still in the box, and the box is still in the hand.", "" }, ReadSeconds, "Key in box in hand, once", [] {
            Entity key = FindByName(Str::Key), box = FindCarried(Str::Box);
            return key && box && key.GetParent() == box && CountCalled(Str::Key) == 1 && CountCalled(Str::Box) == 1 && CountCalled(Str::Jewel) == 1;
        });

        Do({ Titles::Box, "The box is put down in the field.", "box.ClearParent();" }, ReadSeconds, [] {
            Entity box = FindPersistent(Str::Box);
            box.ClearParent();
            Place(box, { 14.0f, 3.5f });
        });
        SaveAndLoad(Titles::Box, "the box on the ground");

        Do({ Titles::Box, "The box is destroyed, and the key with it.", "scene.RemoveEntity( box );" }, ReadSeconds, [] { RemoveFromScene(FindPersistent(Str::Box)); });
        SaveAndLoad(Titles::Box, "box and key are gone");

        Travel({ Titles::Box, "Back to the cave, where that key came from." }, Str::Cave);
        Check({ Titles::Box, "No key and no box here either.", "" }, ReadSeconds, "Gone in the cave too", [] { return CountCalled(Str::Key) == 0 && CountCalled(Str::Box) == 0; });
    }

    void Director::WriteOddChanges() {
        Do({ Titles::Changes, "The gate gets something that it was not built with.", "gate.AddComponent<Hits>();" }, ReadSeconds, [] { FindPersistent(Str::Gate).AddComponent<Hits>().Left = 2; });
        SaveAndLoad(Titles::Changes, "a component more");

        Do({ Titles::Changes, "And it loses something that it was built with: its picture.", "gate.RemoveComponent<SpriteRendererComponent>();" }, ReadSeconds, [] { FindPersistent(Str::Gate).RemoveComponent<SpriteRendererComponent>(); });
        SaveAndLoad(Titles::Changes, "a component less");

        Do({ Titles::Changes, "The picture is back. The barrel is turned, and twice as big.", "transform.Rotation.Z = 0.7f;" }, ReadSeconds, [] {
            FindPersistent(Str::Gate).AddComponent<SpriteRendererComponent>();
            ShowSprite(FindPersistent(Str::Gate), Str::Gate);

            auto& transform = FindPersistent(Str::Barrel).GetComponent<TransformComponent>();
            transform.Rotation.Z = 0.7f;
            transform.Scale = { 2.0f, 2.0f, 1.0f };
        });
        SaveAndLoad(Titles::Changes, "turned and twice as big");

        Do({ Titles::Changes, "A coin goes into the turned barrel. Its place is now counted from there.", "coin.SetParent( barrel );" }, ReadSeconds, [] {
            Entity coin = FindPersistent(Str::Coin);
            coin.SetParent(FindPersistent(Str::Barrel));
            Place(coin, { 0.5f, 0.6f });
        });
        SaveAndLoad(Titles::Changes, "inside something turned");

        Do({ Titles::Changes, "The gate is called Old Gate now.", "gate.SetName( \"Old Gate\" );" }, ReadSeconds, [] { FindPersistent(Str::Gate).SetName("Old Gate"); });
        SaveAndLoad(Titles::Changes, "a new name");

        Do({ Titles::Changes, "Many odd values: quotes, new lines, umlauts, the text \"true\", the biggest number...", "values.Set( \"Quotes\", ... );" }, ReadSeconds, [] {
            SetOddValues(GetValues());
            SetOddValues(FindPersistent(Str::Barrel).GetComponent<PersistentComponent>().GetValues());
        });
        SaveAndLoad(Titles::Changes, "odd values");
        Check({ Titles::Changes, "Each value is the same, and still of the same kind.", "" }, ReadSeconds, "Odd values are the same", [] {
            const bool hasStorage = HasOddValues(GetValues()), hasBarrel = HasOddValues(FindPersistent(Str::Barrel).GetComponent<PersistentComponent>().GetValues());
            return hasStorage && hasBarrel;
        });

        Do({ Titles::Changes, "The friend stays in the cave from now on.", "friend.Reach = Reach::ThisScene;" }, ReadSeconds, [] { FindPersistent(Str::Friend).GetComponent<PersistentComponent>().Reach = Reach::ThisScene; });
        SaveAndLoad(Titles::Changes, "a friend who stays here");

        Travel({ Titles::Changes, "Is the friend in the field? They should not be." }, Str::Field);
        SaveAndLoad(Titles::Changes, "the field without the friend");
        Check({ Titles::Changes, "Nobody here. The friend stayed in the cave.", "" }, ReadSeconds, "Friend isn't in the field", [] { return CountCalled(Str::Friend) == 0; });

        Travel({ Titles::Changes, "Back to the cave." }, Str::Cave);
        Check({ Titles::Changes, "There they are, once.", "" }, ReadSeconds, "Friend is in the cave, once", [] { return CountCalled(Str::Friend) == 1; });
    }

    void Director::WriteBadMoments() {
        m_Steps.push_back({ { Titles::Moments, "Save and leave in the same moment. The save must hold the room that is left.", "Saves::Write( \"Demo\" );  Scenes::Switch( \"Field\" );" }, [this] {
            AskToSave(Str::Demo);
            Scenes::Switch(Str::Field);
        }, [](float ts) { return Scenes::GetCurrentName() == Str::Field && !Scenes::IsSwitching(); }, ReadSeconds });
        Check({ Titles::Moments, "The save says Cave, although we are in the field now.", "" }, ReadSeconds, "Save and leave: room that is left", [] { return ReadSave(Str::Demo).find("Scene: Cave") != std::string::npos; });

        WaitForFade(EndOfFade);
        m_Steps.push_back({ { Titles::Moments, "Save in the middle of a fade. It must wait for the new room.", "Scenes::Switch( \"Cave\" );  ...  Saves::Write( \"Demo\" );" }, [this] {
            Scenes::Switch(Str::Cave);
            m_Round = 0;
        }, [this](float ts) {
            if (++m_Round == FrameInFade)
                AskToSave(Str::Demo);
            return m_Round > FrameInFade && m_Saves.contains(Str::Demo);
        }, ReadSeconds });
        Check({ Titles::Moments, "The fade is over, and the save holds the new room.", "" }, ReadSeconds, "Save in a fade: the new room", [] {
            const std::string saved = ReadSave(Str::Demo);
            return saved.find("Scene: Cave") != std::string::npos && saved.find("From: Field") != std::string::npos;
        });

        Do({ Titles::Moments, "The barrel moves. A save here is called Old...", "Saves::Write( \"Old\" );" }, ReadSeconds, [this] {
            Place(FindPersistent(Str::Barrel), FirstPlace);
            GetValues().Set(Str::Points, 1);
            AskToSave(Str::Old);
        });
        Do({ Titles::Moments, "...then it moves again, and is saved as Demo.", "Saves::Write( \"Demo\" );" }, ReadSeconds, [this] {
            Place(FindPersistent(Str::Barrel), SecondPlace);
            GetValues().Set(Str::Points, 2);
            AskToSave(Str::Demo);
        });
        Travel({ Titles::Moments, "Off to the field, so that both saves are of another room." }, Str::Field);

        Load({ Titles::Moments, "Load Old, from another room.", "Saves::Load( \"Old\" );" }, Str::Old);
        Check({ Titles::Moments, "The barrel is where it was first.", "" }, ReadSeconds, "Older save, from another room", [] { return IsAt(FindPersistent(Str::Barrel), FirstPlace) && GetValues().Get(Str::Points, 0) == 1; });
        Load({ Titles::Moments, "Load Demo, which is newer.", "Saves::Load( \"Demo\" );" }, Str::Demo);
        Check({ Titles::Moments, "The barrel is where it was last.", "" }, ReadSeconds, "Newer save again", [] { return IsAt(FindPersistent(Str::Barrel), SecondPlace) && GetValues().Get(Str::Points, 0) == 2; });

        m_Steps.push_back({ { Titles::Moments, "Load both in one moment. They count one after the other.", "Saves::Load( \"Demo\" );  Saves::Load( \"Old\" );" }, [this] {
            AskToLoad(Str::Demo);
            AskToLoad(Str::Old);
        }, [this](float ts) { return HasLoaded(); } });
        Check({ Titles::Moments, "The last one counts, and nothing is mixed.", "" }, ReadSeconds, "Two loads: the last one counts", [] {
            return IsAt(FindPersistent(Str::Barrel), FirstPlace) && GetValues().Get(Str::Points, 0) == 1 && CountCalled(Str::Barrel) == 1;
        });

        m_Steps.push_back({ { Titles::Moments, "Save and load in one moment. Nothing may change.", "Saves::Write( \"Demo\" );  Saves::Load( \"Demo\" );" }, [this] {
            m_IsFriendStill = true;
            m_Before = DescribeKeptThings();
            AskToSave(Str::Demo);
            AskToLoad(Str::Demo);
        }, [this](float ts) { return HasLoaded(); } });
        Check({ Titles::Moments, "Nothing changed.", "" }, ReadSeconds, "Save and load in one moment", [this] { return IsSame(m_Before, DescribeKeptThings()); });

        WaitForFade(EndOfFade);
        m_Steps.push_back({ { Titles::Moments, "Everything is wrecked while the load is already fading.", "Saves::Load( \"Demo\" );  ...  WreckScene();" }, [this] {
            m_Round = 0;
            AskToLoad(Str::Demo);
        }, [this](float ts) {
            if (++m_Round == FrameInFade)
                WreckScene();
            return m_Round > FrameInFade && HasLoaded();
        } });
        Check({ Titles::Moments, "What happened during the fade is not in the loaded game.", "" }, ReadSeconds, "Wrecked in a loading fade", [this] {
            m_IsFriendStill = false;
            return IsSame(m_Before, DescribeKeptThings());
        });
    }
}
