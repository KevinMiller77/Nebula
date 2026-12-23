#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetManager.h>
#include <Asset/AssetTypes.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    class Rock : public Asset {
    public:
        static constexpr const char* TypeName = "ManagedRock";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override { data["Weight"] = Weight; }
        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Weight = data["Weight"].as<int>();
            return true;
        }

        int Weight = 0;
    };

    class Leaf : public Rock {
    public:
        static constexpr const char* TypeName = "ManagedLeaf";
        const char* GetTypeName() const override { return TypeName; }
    };

    Ref<Rock> MakeRock(const std::string& codeName, int weight) {
        Ref<Rock> rock = CreateRef<Rock>();
        rock->SetCodeName(codeName);
        rock->Weight = weight;
        return rock;
    }

    struct Project {
        TempFolder Folder;

        Project() {
            AssetTypes::Register<Rock>();
            AssetTypes::Register<Leaf>();
            fs::create_directories(Folder / "assets");
            Reopen();
        }

        ~Project() { AssetManager::Open(Folder / "missing"); }

        void Reopen() { REQUIRE(AssetManager::Open(Folder / "assets")); }
    };
}

TEST_SUITE("AssetManager") {
    TEST_CASE("Assets load by code name and ID, also after a move") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        GUID id = rock->GetID();
        REQUIRE(AssetManager::Save(rock, "Rocks/Flat.thebble"));

        rock = nullptr;
        CHECK(AssetManager::Exists<Rock>("Flat"));
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);

        fs::rename(project.Folder / "assets/Rocks", project.Folder / "assets/St\xc3\xb6nes");
        project.Reopen();
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
        CHECK(AssetManager::Load<Rock>(id)->GetID() == id);
    }

    TEST_CASE("An asset in use is shared") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));
        CHECK(AssetManager::Load<Rock>("Flat") == rock);

        std::weak_ptr<Rock> unused = rock;
        rock = nullptr;
        CHECK(unused.expired());
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 7);
    }

    TEST_CASE("Assets that can't be loaded are empty, not null") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        CHECK_FALSE(AssetManager::Exists<Rock>("Flta"));
        REQUIRE(AssetManager::Load<Rock>("Flta"));
        CHECK(AssetManager::Load<Rock>("Flta")->Weight == 0);
        CHECK(AssetManager::Load<Rock>(GUID::Generate())->Weight == 0);
        CHECK(AssetManager::Load<Leaf>(rock->GetID())->Weight == 0);

        rock = nullptr;
        fs::remove(project.Folder / "assets/Flat.thebble");
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 0);
    }

    TEST_CASE("Saving never replaces another asset") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);
        REQUIRE(AssetManager::Save(rock, "Flat.thebble"));

        rock->Weight = 8;
        CHECK(AssetManager::Save(rock, "./Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, "Second.thebble"));

        CHECK_FALSE(AssetManager::Save(MakeRock("Round", 1), "Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 1), "Another.thebble"));
        CHECK_FALSE(fs::exists(project.Folder / "assets/Another.thebble"));

        rock = nullptr;
        CHECK(AssetManager::Load<Rock>("Flat")->Weight == 8);
    }

    TEST_CASE("Assets are only saved where they will be found") {
        Project project;
        Ref<Rock> rock = MakeRock("Flat", 7);

        CHECK_FALSE(AssetManager::Save(rock, "Flat.txt"));
        CHECK_FALSE(AssetManager::Save(rock, "../Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, ".hidden/Flat.thebble"));
        CHECK_FALSE(AssetManager::Save(rock, (project.Folder / "assets/Flat.thebble").u8string()));
        CHECK(project.Folder.FileCount() == 2);
    }

    TEST_CASE("The local files ignore themselves in git") {
        Project project;
        std::string ignore;
        REQUIRE(LoadFile(project.Folder / ".thane/.gitignore", ignore));
        CHECK(ignore == "*\n");
        CHECK(fs::exists(project.Folder / ".thane/index"));

        CHECK_FALSE(AssetManager::Open(project.Folder / "missing"));
        CHECK_FALSE(AssetManager::Save(MakeRock("Flat", 7), "Flat.thebble"));
    }
}
