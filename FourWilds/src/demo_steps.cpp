#include <demo.h>

#include <algorithm>

using namespace Thane;

namespace Demo {
    namespace Titles {
        constexpr char Start[]   = "Things a scene keeps";
        constexpr char IDs[]     = "1. Same ID at each visit  (#468)";
        constexpr char Find[]    = "2. Find by name  (#469)";
        constexpr char Chest[]   = "3. A key in a chest  (#470)";
        constexpr char Potions[] = "4. Drinking potions  (#472)";
        constexpr char Trip[]    = "To the cave and back";
        constexpr char Carry[]   = "5. Carrying a thing along  (#471)";
        constexpr char Keys[]    = "6. Two keys, two IDs  (#472)";
        constexpr char Joins[]   = "7. A friend joins  (#473)";
        constexpr char Barrel[]  = "8. A thing that moved  (#473)";
        constexpr char End[]     = "That was all of it";
    }

    static const Vec2f NewBarrelPlace = { 15.2f, 4.2f };

    static void RemoveFromScene(Entity entity) {
        Scenes::GetCurrent()->RemoveEntity(entity);
    }

    void Director::WriteSteps() {
        WriteFirstVisit();
        WriteReturn();
        WriteTwoKeys();
        WriteFriendAndBarrel();

        WriteSaveSteps();

        Say({ Titles::End, "The game added PersistentComponents, set parents and removed things. The engine did the rest. #467 and #474 are only tests, so they have nothing to show.", "Close the window when you are done." }, 0.0f);
    }

    void Director::WriteFirstVisit() {
        Say({ Titles::Start, "This plays by itself. After each change the game is saved, wrecked and loaded. Each thing shows its name and the end of its ID. Each YES or NO on the right is checked live in this running game." }, 8.0f);
        Do({ Titles::IDs, "Look at the IDs of the chest, the key and the barrel. We leave later, and compare them when we are back.", "chest.AddComponent<PersistentComponent>();" }, 7.0f, [this] {
            for (const char* name : { Str::Chest, Str::Key, Str::Barrel })
                m_FirstIDs[name] = GetIDText(FindByName(name));
        });

        SaveAndLoad(Titles::IDs, "a fresh field");
        Do({ Titles::Find, "The game asks for \"Key\". The arrow shows what it gets. The key's component has no name, so the name of the entity counts.", "scene.FindPersistent( \"Key\" );" }, 2.0f, [this] { m_PointsAt = Str::Key; });
        Prove({ Titles::Find, "The game asks for \"Key\". The arrow shows what it gets. The key's component has no name, so the name of the entity counts.", "scene.FindPersistent( \"Key\" );" }, "Key is found by its name", [] {
            return FindPersistent(Str::Key) && FindPersistent(Str::Key) == FindByName(Str::Key);
        });

        Walk({ Titles::Chest, "The hero takes the key..." }, { 6.0f, 7.6f });
        Do({ Titles::Chest, "The hero takes the key...", "key.SetParent( hero );" }, 2.0f, [this] {
            m_PointsAt.clear();
            PutInto(FindPersistent(Str::Key), FindPersistent(Str::Hero), CarriedPlace);
        });
        SaveAndLoad(Titles::Chest, "a key in the hand");
        Walk({ Titles::Chest, "...and puts it into the chest." }, { 4.2f, 7.8f });
        Do({ Titles::Chest, "...and puts it into the chest. Is it still in there when we come back?", "key.SetParent( chest );" }, 5.0f, [] {
            PutInto(FindPersistent(Str::Key), FindPersistent(Str::Chest), InChestPlace);
            ShowSprite(FindPersistent(Str::Chest), SpriteNames::OpenChest);
        });

        SaveAndLoad(Titles::Chest, "a key in the chest");
        Walk({ Titles::Potions, "The red potion has a PersistentComponent. The blue one has none." }, { 3.9f, 4.2f }, 5.0f);
        Do({ Titles::Potions, "The hero drinks the red one...", "scene.RemoveEntity( redPotion );" }, 2.5f, [] { RemoveFromScene(FindByName(SpriteNames::RedPotion)); });
        Walk({ Titles::Potions, "...and the blue one." }, { 5.1f, 4.2f });
        Do({ Titles::Potions, "...and the blue one. Both are gone now.", "scene.RemoveEntity( bluePotion );" }, 3.0f, [] { RemoveFromScene(FindByName(SpriteNames::BluePotion)); });
        SaveAndLoad(Titles::Potions, "a potion that is drunk");
    }

    void Director::WriteReturn() {
        Travel({ Titles::Trip, "The hero leaves. The whole field is deleted now." }, Str::Cave);
        Say({ Titles::Trip, "This is the cave. It has a key of its own. Now back to the field, which is built again from nothing." }, 5.0f);
        SaveAndLoad(Titles::Trip, "a room seen for the first time");
        Travel({ Titles::Trip, "Back to the field." }, Str::Field);

        SaveAndLoad(Titles::Trip, "back in the field");
        Prove({ Titles::IDs, "The same IDs as before. That is how the engine knows the things again." }, "Same IDs after a trip", [this] {
            return std::all_of(m_FirstIDs.begin(), m_FirstIDs.end(), [](const auto& first) { return GetIDText(FindByName(first.first)) == first.second; });
        });
        Prove({ Titles::Chest, "The key is still in the chest." }, "Key is still in the chest", [] {
            Entity key = FindPersistent(Str::Key);
            return key && key.GetParent() && key.GetParent() == FindPersistent(Str::Chest);
        });
        Prove({ Titles::Potions, "The red potion stays gone. The blue one is back, because nobody asked to keep it." }, "Red stays gone, blue is back", [] {
            return !FindByName(SpriteNames::RedPotion) && FindByName(SpriteNames::BluePotion);
        });
    }

    void Director::WriteTwoKeys() {
        Walk({ Titles::Carry, "The hero takes the key out of the chest." }, { 4.2f, 7.8f });
        Do({ Titles::Carry, "The hero carries the key. Only the hero is set to go to every scene. The key is not.", "key.SetParent( hero );" }, 5.0f, [this] {
            Entity key = FindPersistent(Str::Key);
            m_CarriedKeyID = GetIDText(key);
            PutInto(key, FindPersistent(Str::Hero), CarriedPlace);
            ShowSprite(FindPersistent(Str::Chest), Str::Chest);
        });
        Travel({ Titles::Carry, "To the cave with it." }, Str::Cave);
        SaveAndLoad(Titles::Carry, "a key from another room");
        Prove({ Titles::Carry, "The key came along, because the hero holds it." }, "Carried key came along", [this] { return GetIDText(FindCarried(Str::Key)) == m_CarriedKeyID; });

        Prove({ Titles::Keys, "Two keys, both called Key, with two IDs. Before this change, the cave lost its own key here." }, "Two keys, two IDs", [this] {
            Entity own = FindPersistent(Str::Key);
            return CountCalled(Str::Key) == 2 && own && FindCarried(Str::Key) && GetIDText(own) != m_CarriedKeyID;
        });
        Walk({ Titles::Keys, "The hero opens the gate with the carried key." }, { 10.0f, 7.0f });
        Do({ Titles::Keys, "The carried key is used up.", "scene.RemoveEntity( carriedKey );" }, 4.0f, [] {
            RemoveFromScene(FindCarried(Str::Key));
            ShowSprite(FindPersistent(Str::Gate), SpriteNames::OpenGate);
        });

        SaveAndLoad(Titles::Keys, "a key that is used up");
        Travel({ Titles::Keys, "Back to the field, where the used key came from." }, Str::Field);
        SaveAndLoad(Titles::Keys, "the field without its key");
        Prove({ Titles::Keys, "The field doesn't make its key again, although it was used up in the cave." }, "Used key isn't made again", [] { return CountCalled(Str::Key) == 0; });
    }

    void Director::WriteFriendAndBarrel() {
        Walk({ Titles::Joins, "The friend is a plain part of the field, built at each visit." }, { 12.8f, 7.8f }, 5.0f);
        Do({ Titles::Joins, "Now the friend joins the hero, in the middle of the game.", "friend.AddComponent<PersistentComponent>( \"Friend\", Reach::EveryScene );" }, 5.0f, [] {
            FindByName(Str::Friend).AddComponent<PersistentComponent>(Str::Friend, Reach::EveryScene);
        });

        SaveAndLoad(Titles::Joins, "a friend who joined");
        Walk({ Titles::Barrel, "The hero also wants the barrel." }, { 11.5f, 3.6f });
        Do({ Titles::Barrel, "Two hits. The barrel has 1 of 3 left.", "barrel.GetComponent<Hits>().Left = 1;" }, 4.0f, [] { FindPersistent(Str::Barrel).GetComponent<Hits>().Left = 1; });
        Do({ Titles::Barrel, "The hero picks it up.", "barrel.SetParent( hero );" }, 2.5f, [] { PutInto(FindPersistent(Str::Barrel), FindPersistent(Str::Hero), CarriedPlace); });
        SaveAndLoad(Titles::Barrel, "a hit barrel in the hand");
        Travel({ Titles::Barrel, "To the cave, with the friend and the barrel." }, Str::Cave);

        Prove({ Titles::Keys, "The cave's own key is still here. Using the other one didn't touch it." }, "Cave still has its own key", [] { return CountCalled(Str::Key) == 1 && FindPersistent(Str::Key); });
        Walk({ Titles::Barrel, "The barrel gets a new place here." }, { 14.0f, 4.2f });
        Do({ Titles::Barrel, "The hero puts it down. It is a thing of the cave now.", "barrel.ClearParent();" }, 4.0f, [] {
            Entity barrel = FindPersistent(Str::Barrel);
            barrel.ClearParent();
            Place(barrel, NewBarrelPlace);
            barrel.GetComponent<SpriteRendererComponent>().SortOffset = 0.0f;
        });

        SaveAndLoad(Titles::Barrel, "a barrel that moved here");
        Travel({ Titles::Joins, "Home again. Before this change, the friend was there twice now." }, Str::Field);
        SaveAndLoad(Titles::Joins, "home with a friend");
        Prove({ Titles::Joins, "One friend, not two." }, "One friend at home, not two", [] { return CountCalled(Str::Friend) == 1; });
        Prove({ Titles::Barrel, "And no barrel here. The field knows that it moved out." }, "Field makes no second barrel", [] { return CountCalled(Str::Barrel) == 0; });

        Travel({ Titles::Barrel, "One last look into the cave." }, Str::Cave);
        Prove({ Titles::Barrel, "The barrel stands where the hero left it. It still has 1 of 3 left, and its old ID." }, "Barrel stands there, still hit", [this] {
            Entity barrel = FindPersistent(Str::Barrel);
            return barrel && (GetPlace(barrel) - NewBarrelPlace).Magnitude() < 0.01f && barrel.GetComponent<Hits>().Left == 1 && GetIDText(barrel) == m_FirstIDs[Str::Barrel];
        });
    }
}
