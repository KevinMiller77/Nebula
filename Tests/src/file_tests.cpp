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

    TEST_CASE("A file name works on every system") {
        for (const char* name : { "Slot1", "Slot 1", "Bäume", "v1.2", "console" }) {
            CAPTURE(name);
            CHECK(Thane::IsPortableFileName(name));
        }

        for (const char* name : { "", ".", "..", ".hidden", "ends.", "ends ", "a/b", "a\\b", "C:", "what?", "a*", "a<b", "a>b", "a|b", "\"a\"", "a\nb", "con", "NUL.txt", "prn", "aux", "Com1", "LPT1" }) {
            CAPTURE(name);
            CHECK_FALSE(Thane::IsPortableFileName(name));
        }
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

    TEST_CASE("Loading a missing file or a folder fails") {
        TempFolder folder;
        std::string loaded;
        CHECK_FALSE(Thane::LoadFile(folder / "missing", loaded));

        std::filesystem::create_directory(folder / "inside");
        CHECK_FALSE(Thane::LoadFile(folder / "inside", loaded));
    }

    TEST_CASE("Listing a folder skips hidden files and folders") {
        TempFolder folder;
        for (const char* name : { "b", "a/c", ".hidden", ".git/config", "a/.hidden" })
            REQUIRE(Thane::SaveFile(folder / name, "text"));

        CHECK(Thane::ListVisibleFiles(folder.Path()) == std::vector<std::filesystem::path> { folder / "a/c", folder / "b" });
        CHECK(Thane::ListVisibleFiles(folder / "missing").empty());
    }

    TEST_CASE("Empty files load") {
        TempFolder folder;
        REQUIRE(Thane::SaveFile(folder / "empty", ""));

        std::string loaded = "old";
        CHECK(Thane::LoadFile(folder / "empty", loaded));
        CHECK(loaded.empty());
    }
}
