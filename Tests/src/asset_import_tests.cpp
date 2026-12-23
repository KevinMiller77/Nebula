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

    class FileList : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "FileList";
        const char* GetTypeName() const override { return TypeName; }

        bool Import(const fs::path& folder) override {
            Imports++;
            return fs::is_directory(folder);
        }

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }

        static inline int Imports = 0;
    };

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Note>();
            AssetTypes::Register<FileList>();
            Write("raw/notes/tree.txt", "oak");
        }

        ~Project() { AssetManager::Open(Folder / "missing", "raw"); }

        void Write(const std::string& path, const std::string& text) { REQUIRE(SaveFile(Folder / path, text)); }
        void Start() { REQUIRE(AssetManager::Open(Folder.Path(), "raw")); }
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
        project.Write("raw/notes/tree.txt", "birch");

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

        SUBCASE("After a checkout") { fs::last_write_time(project.Folder / "raw/notes/tree.txt", saved + std::chrono::hours(1)); }
        SUBCASE("On another computer") { fs::remove_all(project.Folder / ".thane"); }

        project.Start();
        CHECK(fs::last_write_time(thebble) == saved);
    }

    TEST_CASE("A handle that names another file imports it") {
        Project project;
        project.Write("raw/notes/pine.txt", "fir");
        fs::last_write_time(project.Folder / "raw/notes/pine.txt", fs::last_write_time(project.Folder / "raw/notes/tree.txt"));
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

        fs::remove(project.Folder / "raw/notes/tree.txt");
        project.Start();
        CHECK(tree.Load()->GetText() == "oak");
        CHECK(missing.Load()->GetText() == "");
    }

    TEST_CASE("A source that can't be used keeps the old asset") {
        Project project;
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        project.Start();

        project.Write("raw/notes/tree.txt", "! half saved");
        project.Start();
        CHECK(tree.Load()->GetText() == "oak");

        project.Write("raw/notes/tree.txt", "birch");
        project.Start();
        CHECK(tree.Load()->GetText() == "birch");
    }

    TEST_CASE("A folder is imported again when a file in it changes") {
        Project project;
        project.Write("raw/notes/pine.txt", "fir");
        AssetHandle<FileList> notes { "Notes", "notes" };

        FileList::Imports = 0;
        project.Start();
        project.Start();
        CHECK(FileList::Imports == 1);

        SUBCASE("Added") { project.Write("raw/notes/elm.txt", "elm"); }
        SUBCASE("Edited") { project.Write("raw/notes/pine.txt", "larch"); }
        SUBCASE("Renamed") { fs::rename(project.Folder / "raw/notes/pine.txt", project.Folder / "raw/notes/ash.txt"); }
        SUBCASE("Removed") { fs::remove(project.Folder / "raw/notes/pine.txt"); }

        project.Start();
        CHECK(FileList::Imports == 2);
    }

    TEST_CASE("Empty sources and repeated names are refused") {
        Project project;
        project.Write("raw/empty.txt", "");
        AssetHandle<Note> empty { "Empty", "empty.txt" };
        AssetHandle<Note> tree { "Tree", "notes/tree.txt" };
        AssetHandle<Note> second { "Tree", "empty.txt" };

        project.Start();
        CHECK_FALSE(AssetManager::Exists<Note>("Empty"));
        CHECK(second.Load()->GetText() == "oak");
    }

    TEST_CASE("Assets from outside the raw folder go to the top") {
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

    TEST_CASE("A file is imported without a handle, and remembers where it came from") {
        Project project;
        project.Start();

        Ref<Note> tree = CreateRef<Note>();
        tree->SetCodeName("Tree");
        REQUIRE(AssetManager::Import(tree, project.Folder / "raw/notes/tree.txt"));

        std::vector<AssetEntry> assets = AssetManager::GetAll();
        REQUIRE(assets.size() == 1);
        CHECK(assets[0].Path == "notes/Tree.thebble");
        CHECK(AssetManager::Load(assets[0]) == tree);

        project.Write("raw/notes/tree.txt", "birch");
        project.Start();
        fs::path source = AssetManager::GetSource(tree->GetID());
        CHECK(fs::equivalent(source, project.Folder / "raw/notes/tree.txt"));
        REQUIRE(AssetManager::Import(AssetManager::Load<Note>("Tree"), source));
        CHECK(AssetManager::Load<Note>("Tree")->GetText() == "birch");
        CHECK(AssetManager::GetAll()[0].Header.ID == tree->GetID());
    }

    TEST_CASE("A file from outside the project is imported to the chosen place") {
        Project project;
        project.Start();
        TempFolder downloads;
        REQUIRE(SaveFile(downloads / "rock.txt", "flat"));

        Ref<Note> rock = CreateRef<Note>();
        CHECK_FALSE(AssetManager::Import(rock, downloads / "missing.txt", "Rock.thebble"));
        REQUIRE(AssetManager::Import(rock, downloads / "rock.txt", "stones/Rock.thebble"));
        CHECK(fs::exists(project.Folder / "assets/stones/Rock.thebble"));
        CHECK(fs::equivalent(AssetManager::GetSource(rock->GetID()), downloads / "rock.txt"));
    }
}
