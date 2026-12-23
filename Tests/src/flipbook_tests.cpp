#include <doctest/doctest.h>

#include <Animation/Flipbook.h>
#include <Asset/AssetFile.h>
#include <Asset/AssetHandle.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    const std::string s_Red  = "P6 1 1 255\n" + std::string("\xff\0\0", 3);
    const std::string s_Blue = "P6 1 1 255\n" + std::string("\0\0\xff", 3);

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Flipbook>();
            AssetTypes::Register<Sprite>();
            AssetTypes::Register<TileSet>();

            Write("walk/1.png", s_Blue);
            Write("walk/0.png", s_Red);
            Write("walk/notes.txt", "not a picture");
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        fs::path Raw(const std::string& path) { return Folder / ("raw/" + path); }
        void Write(const std::string& path, const std::string& text) { REQUIRE(SaveFile(Raw(path), text)); }
        void Start() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
    };

    std::string PictureNames(const Flipbook& book) {
        std::string names;
        for (uint32_t i = 0; i < book.GetFrameCount(); i++)
            names += book.GetFrame(i).Picture.Name + " ";

        return names;
    }
}

TEST_SUITE("Flipbook") {
    TEST_CASE("A folder of pictures becomes frames in name order") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();

        Ref<Flipbook> book = walk.Load();
        CHECK(PictureNames(*book) == "0.png 1.png ");
        CHECK(book->GetFrame(1).Picture.File == std::vector<uint8_t>(s_Blue.begin(), s_Blue.end()));
    }

    TEST_CASE("Changes in the folder are imported at the next start") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();
        GUID id = walk.Load()->GetID();

        SUBCASE("Added") {
            project.Write("walk/2.png", s_Red);
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "0.png 1.png 2.png ");
        }
        SUBCASE("Removed") {
            fs::remove(project.Raw("walk/0.png"));
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "1.png ");
        }
        SUBCASE("Renamed") {
            fs::rename(project.Raw("walk/0.png"), project.Raw("walk/2.png"));
            project.Start();
            CHECK(PictureNames(*walk.Load()) == "1.png 2.png ");
        }
        SUBCASE("Edited") {
            project.Write("walk/0.png", s_Blue + "#");
            project.Start();
            CHECK(walk.Load()->GetFrame(0).Picture.File.size() == s_Blue.size() + 1);
        }

        CHECK(walk.Load()->GetID() == id);
    }

    TEST_CASE("Importing again keeps how long each picture is held") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));
        book.SetHoldTicks(1, 3);

        project.Write("walk/00.png", s_Red);
        REQUIRE(book.Import(project.Raw("walk")));
        CHECK(PictureNames(book) == "0.png 00.png 1.png ");
        CHECK(book.GetFrame(2).HoldTicks == 3);
        CHECK(book.GetTickCount() == 5);
    }

    TEST_CASE("Pictures stand on the flipbook's pivot, also after importing again") {
        Project project;
        AssetHandle<Flipbook> walk { "Walk", "walk" };
        project.Start();

        {
            Ref<Flipbook> book = walk.Load();
            CHECK(book->GetSprite(0)->GetPixelsPerUnit() == Sprite::DefaultPixelsPerUnit);

            book->SetPivot({ 3.0f, 2.0f });
            book->SetPixelsPerUnit(16.0f);
            CHECK(book->GetSprite(0)->GetPivot() == Vec2f(3.0f, 2.0f));
            REQUIRE(AssetManager::Save(book, "Walk.thebble"));
        }

        project.Write("walk/2.png", s_Red);
        project.Start();

        Ref<Flipbook> loaded = walk.Load();
        REQUIRE(loaded->GetFrameCount() == 3);
        CHECK(loaded->GetSprite(2)->GetPivot() == Vec2f(3.0f, 2.0f));
        CHECK(loaded->GetSprite(2)->GetPixelsPerUnit() == 16.0f);
    }

    TEST_CASE("A folder that can't be used changes nothing") {
        Project project;
        Flipbook book;
        REQUIRE(book.Import(project.Raw("walk")));

        fs::create_directories(project.Raw("empty"));
        CHECK_FALSE(book.Import(project.Raw("empty")));
        CHECK_FALSE(book.Import(project.Raw("missing")));

        project.Write("walk/2.png", "half saved");
        CHECK_FALSE(book.Import(project.Raw("walk")));
        CHECK(book.GetFrameCount() == 2);
    }

    TEST_CASE("Frames from sprites and tile sets are saved as links") {
        Project project;
        project.Start();

        Ref<Sprite> sprite = CreateRef<Sprite>();
        Ref<TileSet> tiles = CreateRef<TileSet>();

        Flipbook book;
        book.AddFrame(sprite, 2);
        book.AddFrame(tiles, 7);
        REQUIRE(AssetFile::Save(book, project.Folder / "Book.thebble"));

        Ref<Flipbook> loaded = AssetFile::Load<Flipbook>(project.Folder / "Book.thebble");
        REQUIRE(loaded);
        REQUIRE(loaded->GetFrameCount() == 2);
        CHECK(loaded->GetFrame(0).Sprite.GetID() == sprite->GetID());
        CHECK(loaded->GetFrame(0).HoldTicks == 2);
        CHECK(loaded->GetFrame(1).Tiles.GetID() == tiles->GetID());
        CHECK(loaded->GetFrame(1).Tile == 7);
    }
}
