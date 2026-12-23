#include <doctest/doctest.h>

#include <Asset/AssetHandle.h>
#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Asset/CopiedFileAsset.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    class Note : public CopiedFileAsset {
    public:
        static constexpr const char* TypeName = "Note";
        const char* GetTypeName() const override { return TypeName; }

        std::string GetText() const { return std::string(GetFile().begin(), GetFile().end()); }

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override { return !file.empty() && file[0] != '!'; }
        void OnFileChanged() override {}
    };

    class CheckedNote : public Note {
    public:
        static constexpr const char* TypeName = "CheckedNote";
        const char* GetTypeName() const override { return TypeName; }

        bool ImportsOnlyEdits() const override { return true; }
    };

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Note>();
            AssetTypes::Register<CheckedNote>();
            Write("assets/notes/tree.txt", "oak");
        }

        ~Project() { AssetManager::Open(Folder / "missing"); }

        void Write(const std::string& path, const std::string& text) { REQUIRE(SaveFile(Folder / path, text)); }
        void Start() { REQUIRE(AssetManager::Open(Folder / "assets")); }
    };
}

TEST_SUITE("AssetHandle") {
    TEST_CASE("Declared assets are imported once") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };

        project.Start();
        CHECK(tree.Load()->GetText() == "oak");
        GUID id = tree.Load()->GetID();

        fs::path thebble = project.Folder / "assets/notes/Tree.thebble";
        fs::file_time_type saved = fs::last_write_time(thebble);
        project.Start();
        CHECK(fs::last_write_time(thebble) == saved);
        CHECK(tree.Load()->GetID() == id);
    }

    TEST_CASE("A changed source is imported again, wherever the asset is") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        project.Start();
        GUID id = tree.Load()->GetID();

        fs::create_directories(project.Folder / "assets/moved");
        fs::rename(project.Folder / "assets/notes/Tree.thebble", project.Folder / "assets/moved/Any.thebble");
        project.Write("assets/notes/tree.txt", "birch");

        project.Start();
        CHECK(tree.Load()->GetText() == "birch");
        CHECK(tree.Load()->GetID() == id);
        CHECK_FALSE(fs::exists(project.Folder / "assets/notes/Tree.thebble"));
    }

    TEST_CASE("A source with only a new date changes nothing") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        project.Start();

        fs::path thebble = project.Folder / "assets/notes/Tree.thebble";
        fs::file_time_type saved = fs::last_write_time(thebble);

        SUBCASE("After a checkout") { fs::last_write_time(project.Folder / "assets/notes/tree.txt", saved + std::chrono::hours(1)); }
        SUBCASE("On another computer") { fs::remove_all(project.Folder / ".thane"); }

        project.Start();
        CHECK(fs::last_write_time(thebble) == saved);
    }

    TEST_CASE("An asset that imports only edits keeps what another computer saved") {
        Project project;
        AssetHandle<CheckedNote> tree { "Tree", "notes/tree.txt" };
        project.Start();

        fs::remove_all(project.Folder / ".thane");
        project.Write("assets/notes/tree.txt", "birch");
        project.Start();
        CHECK(tree.Load()->GetText() == "oak");

        project.Write("assets/notes/tree.txt", "maple");
        project.Start();
        CHECK(tree.Load()->GetText() == "maple");
    }

    TEST_CASE("A handle that names another file imports it") {
        Project project;
        project.Write("assets/notes/pine.txt", "fir");
        fs::last_write_time(project.Folder / "assets/notes/pine.txt", fs::last_write_time(project.Folder / "assets/notes/tree.txt"));
        {
            AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
            project.Start();
        }

        AssetHandle<Note> tree { "Tree", "notes/pine.txt" };
        project.Start();
        CHECK(tree.Load()->GetText() == "fir");
    }

    TEST_CASE("The source can be deleted after importing") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        AssetHandle<Note> missing { "Missing", "notes/missing.txt" };
        project.Start();

        fs::remove(project.Folder / "assets/notes/tree.txt");
        project.Start();
        CHECK(tree.Load()->GetText() == "oak");
        CHECK(missing.Load()->GetText() == "");
    }

    TEST_CASE("A source that can't be used keeps the old asset") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        project.Start();

        project.Write("assets/notes/tree.txt", "! half saved");
        project.Start();
        CHECK(tree.Load()->GetText() == "oak");

        project.Write("assets/notes/tree.txt", "birch");
        project.Start();
        CHECK(tree.Load()->GetText() == "birch");
    }

    TEST_CASE("Empty sources and repeated names are refused") {
        Project project;
        project.Write("assets/empty.txt", "");
        AssetHandle<Note> empty { "Empty", "empty.txt" };
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        AssetHandle<Note> second { "Tree", "empty.txt" };

        project.Start();
        CHECK_FALSE(AssetManager::Exists<Note>("Empty"));
        CHECK(second.Load()->GetText() == "oak");
    }

    TEST_CASE("Sources outside the asset folder go to its top") {
        Project project;
        project.Write("art/rock.txt", "flat");
        project.Write("art/pond.txt", "deep");
        AssetHandle<Note> rock { "Rock", "../art/rock.txt" };
        AssetHandle<Note> pond { "Pond", (project.Folder / "art/pond.txt").u8string() };

        project.Start();
        CHECK(rock.Load()->GetText() == "flat");
        CHECK(pond.Load()->GetText() == "deep");
        CHECK(fs::exists(project.Folder / "assets/Rock.thebble"));
        CHECK(fs::exists(project.Folder / "assets/Pond.thebble"));
    }
}
