#include <doctest/doctest.h>

#include <Utils/FileIO.h>

#include "temp_folder.h"

TEST_SUITE("FileIO") {
    TEST_CASE("Saved bytes come back unchanged") {
        TempFolder folder;
        const std::string contents("line\r\nline\n\0\xff end", 18);

        REQUIRE(Thane::SaveFile(folder / "Bäume.bin", contents));

        std::string loaded;
        REQUIRE(Thane::LoadFile(folder / "Bäume.bin", loaded));
        CHECK(loaded == contents);
    }

    TEST_CASE("Saving replaces the old file and leaves nothing behind") {
        TempFolder folder;
        REQUIRE(Thane::SaveFile(folder / "file", "a long first version"));
        REQUIRE(Thane::SaveFile(folder / "file", "second"));

        std::string loaded;
        REQUIRE(Thane::LoadFile(folder / "file", loaded));
        CHECK(loaded == "second");
        CHECK(folder.FileCount() == 1);
    }

    TEST_CASE("A save makes missing folders") {
        TempFolder folder;
        CHECK(Thane::SaveFile(folder / "a/b/file", "text"));
        CHECK(std::filesystem::exists(folder / "a/b/file"));
    }

    TEST_CASE("A failed save changes nothing") {
        TempFolder folder;
        std::filesystem::create_directories(folder / "taken/inside");

        CHECK_FALSE(Thane::SaveFile(folder / "taken", "text"));
        CHECK(std::filesystem::is_directory(folder / "taken/inside"));
        CHECK(folder.FileCount() == 1);
    }

    TEST_CASE("Loading a missing file fails") {
        TempFolder folder;
        std::string loaded;
        CHECK_FALSE(Thane::LoadFile(folder / "missing", loaded));
    }
}
