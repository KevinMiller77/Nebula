#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Animation/AnimSet.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Math/Direction.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

TEST_SUITE("AnimSequence") {
    TEST_CASE("Frames are held for whole ticks") {
        Flipbook book;
        CHECK(book.GetFrameIndexAt(4, true) == 0);

        book.AddFrame(Ref<Texture2D>());
        book.AddFrame(Ref<Texture2D>(), 2);

        CHECK(book.GetFrameIndexAt(0, true) == 0);
        CHECK(book.GetFrameIndexAt(2, true) == 1);
        CHECK(book.GetFrameIndexAt(3, true) == 0);
        CHECK(book.GetFrameIndexAt(-1, true) == 1);
        CHECK(book.GetFrameIndexAt(9, false) == 1);
    }

    TEST_CASE("The sequence sets the speed of its flipbooks") {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        book->AddFrame(Ref<Texture2D>());
        book->AddFrame(Ref<Texture2D>(), 3);

        AnimSequence sequence;
        sequence.SetFlipbook(book);
        sequence.SetFramesPerSecond(8.0f);

        CHECK(sequence.GetLength(0.0f) == doctest::Approx(0.5f));
        CHECK(sequence.GetTickAt(0.25f) == 2);
    }

    TEST_CASE("It ends with its last tick, also when the seconds are rounded") {
        Ref<Flipbook> book = CreateRef<Flipbook>();
        for (int i = 0; i < 9; i++)
            book->AddFrame(Ref<Texture2D>());

        AnimSequence sequence;
        CHECK(sequence.HasEndedAt(0.0f, 0.0f));

        sequence.SetFlipbook(book);
        sequence.SetFramesPerSecond(25.0f);

        float time = 0.0f;
        for (int i = 0; i < 12; i++) {
            CHECK_FALSE(sequence.HasEndedAt(time, 0.0f));
            time += 0.02f * 1.5f;
        }

        CHECK(time < sequence.GetLength(0.0f));
        CHECK(book->GetFrameIndexAt(sequence.GetTickAt(time), true) == 0);
        CHECK(sequence.HasEndedAt(time, 0.0f));
    }

    TEST_CASE("Saving keeps everything") {
        TempFolder folder;
        AssetTypes::Register<Flipbook>();
        AssetTypes::Register<AnimSequence>();

        AnimSequence sequence(4);
        sequence.SetDirection(Direction::North, CreateRef<Flipbook>());
        sequence.SetDirection(Direction::East, CreateRef<Flipbook>(), true);
        sequence.SetFramesPerSecond(10.0f);
        sequence.SetLooping(false);
        sequence.AddNotify(4, "Step");
        REQUIRE(AssetFile::Save(sequence, folder / "Walk.thebble"));

        Ref<AnimSequence> loaded = AssetFile::Load<AnimSequence>(folder / "Walk.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetDirectionCount() == 4);
        CHECK(loaded->GetFramesPerSecond() == 10.0f);
        CHECK_FALSE(loaded->IsLooping());
        REQUIRE(loaded->GetNotifies().size() == 1);
        CHECK(loaded->GetNotifies()[0].Frame == 4);
        CHECK(loaded->GetNotifies()[0].Name == "Step");

        bool flipX = false;
        loaded->GetFlipbook(Direction::East, &flipX);
        CHECK(flipX);
        loaded->GetFlipbook(Direction::North, &flipX);
        CHECK_FALSE(flipX);

        REQUIRE(AssetFile::Save(*loaded, folder / "Again.thebble"));
        std::string first, second;
        REQUIRE(LoadFile(folder / "Walk.thebble", first));
        REQUIRE(LoadFile(folder / "Again.thebble", second));
        CHECK(first == second);
    }

    TEST_CASE("A notify without a name in the file gets one") {
        AnimSequence sequence;
        REQUIRE(sequence.Deserialize(YAML::Load("{ FramesPerSecond: 12, Notifies: [{ Frame: 1, Name: }, { Frame: 2 }, { Frame: 3, Name: Step }] }"), 1));
        REQUIRE(sequence.GetNotifies().size() == 3);
        CHECK(sequence.GetNotifies()[0].Name == "Notify");
        CHECK(sequence.GetNotifies()[1].Name == "Notify");
        CHECK(sequence.GetNotifies()[2].Name == "Step");
    }

    TEST_CASE("A speed or direction count that makes no sense is refused") {
        AnimSequence sequence;
        CHECK(sequence.Deserialize(YAML::Load("{ FramesPerSecond: 12 }"), 1));
        CHECK_FALSE(sequence.Deserialize(YAML::Load("{ FramesPerSecond: 0 }"), 1));
        CHECK_FALSE(sequence.Deserialize(YAML::Load("{ FramesPerSecond: 12, DirectionCount: 0 }"), 1));
        CHECK_FALSE(sequence.Deserialize(YAML::Load("{ FramesPerSecond: 12, DirectionCount: 1000000 }"), 1));
    }
}

TEST_SUITE("AnimSet") {
    TEST_CASE("Sequences are saved as links under their names") {
        AnimSet animSet;
        Ref<AnimSequence> walk = CreateRef<AnimSequence>();
        animSet.AddSequence("Walk", walk);
        animSet.AddSequence("Idle");

        YAML::Node data;
        animSet.Serialize(data);
        CHECK(data["Sequences"].size() == 2);
        CHECK(data["Sequences"]["Walk"].as<std::string>() == walk->GetID().ToString());

        AnimSet loaded;
        REQUIRE(loaded.Deserialize(data, 1));
        CHECK(loaded.GetSequence("Walk"));
        CHECK_FALSE(loaded.GetSequence("Run"));
    }

    TEST_CASE("A sequence never takes the place of another one") {
        AnimSet animSet;
        Ref<AnimSequence> walk = CreateRef<AnimSequence>();
        CHECK(animSet.AddSequence("Walk", walk) == "Walk");
        CHECK(animSet.AddSequence("Walk", CreateRef<AnimSequence>()) == "Walk1");
        CHECK(animSet.AddSequence("", CreateRef<AnimSequence>()) == "Sequence");
        CHECK(animSet.GetSequence("Walk") == walk);
    }
}
