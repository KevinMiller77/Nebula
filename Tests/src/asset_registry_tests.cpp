#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetRegistry.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    class Rock : public Asset {
    public:
        static constexpr const char* TypeName = "Rock";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }
    };

    struct AssetFolder {
        TempFolder Folder;
        AssetRegistry Registry;

        AssetFolder() { fs::create_directories(Folder / "assets"); }

        fs::path Path(const std::string& name) const { return Folder / ("assets/" + name); }

        void Scan() { Registry.Scan(Folder / "assets", Folder / "index"); }
        void ForgetIndex() { fs::remove(Folder / "index"); }

        GUID Make(const std::string& path) {
            Rock asset;
            REQUIRE(AssetFile::Save(asset, Path(path)));
            return asset.GetID();
        }

        void Move(const std::string& from, const std::string& to) {
            fs::create_directories(Path(to).parent_path());
            fs::rename(Path(from), Path(to));
        }

        void Copy(const std::string& from, const std::string& to) { fs::copy(Path(from), Path(to), fs::copy_options::recursive); }

        std::string Find(const GUID& id) const {
            const AssetEntry* entry = Registry.Find(id);
            return entry ? entry->Path : "";
        }
    };
}

TEST_SUITE("AssetRegistry") {
    TEST_CASE("Assets are found after files and folders move") {
        AssetFolder assets;
        GUID flat = assets.Make("Rocks/Flat.thebble");
        GUID round = assets.Make("Rocks/Round.thebble");
        assets.Scan();
        CHECK(assets.Find(flat) == "Rocks/Flat.thebble");
        CHECK(assets.Find(round) == "Rocks/Round.thebble");

        assets.Move("Rocks", "Nature/Stones");
        assets.Scan();
        CHECK(assets.Find(flat) == "Nature/Stones/Flat.thebble");
        CHECK(assets.Find(round) == "Nature/Stones/Round.thebble");

        assets.Move("Nature/Stones/Flat.thebble", "Temp.thebble");
        assets.Move("Nature/Stones/Round.thebble", "Nature/Stones/Flat.thebble");
        assets.Move("Temp.thebble", "Nature/Stones/Round.thebble");
        assets.Scan();
        CHECK(assets.Find(flat) == "Nature/Stones/Round.thebble");
        CHECK(assets.Find(round) == "Nature/Stones/Flat.thebble");
    }

    TEST_CASE("A copy is ignored") {
        AssetFolder assets;
        GUID id = assets.Make("Rocks/Rock.thebble");
        assets.Scan();

        assets.Copy("Rocks/Rock.thebble", "A copy.thebble");
        assets.Copy("Rocks", "Another");
        for (int start = 0; start < 2; start++) {
            assets.Scan();
            CHECK(assets.Find(id) == "Rocks/Rock.thebble");
        }
    }

    TEST_CASE("An unknown original is a guess that isn't remembered") {
        AssetFolder assets;
        GUID id = assets.Make("Rock.thebble");
        assets.Scan();

        assets.Copy("Rock.thebble", "B.thebble");
        assets.Move("Rock.thebble", "C.thebble");
        assets.Scan();
        CHECK(assets.Find(id) == "B.thebble");

        assets.Copy("B.thebble", "A.thebble");
        assets.Scan();
        CHECK(assets.Find(id) == "A.thebble");

        fs::remove(assets.Path("A.thebble"));
        fs::remove(assets.Path("B.thebble"));
        assets.Scan();
        assets.Copy("C.thebble", "B.thebble");
        assets.Scan();
        CHECK(assets.Find(id) == "C.thebble");

        assets.ForgetIndex();
        assets.Scan();
        CHECK(assets.Find(id) == "B.thebble");
    }

    TEST_CASE("A file that comes back is still the original") {
        AssetFolder assets;
        GUID id = assets.Make("Rock.thebble");
        assets.Scan();

        fs::rename(assets.Path("Rock.thebble"), assets.Folder / "away");
        assets.Scan();
        CHECK(assets.Find(id) == "");

        fs::rename(assets.Folder / "away", assets.Path("Rock.thebble"));
        assets.Copy("Rock.thebble", "A copy.thebble");
        assets.Scan();
        CHECK(assets.Find(id) == "Rock.thebble");
    }

    TEST_CASE("Broken and hidden files are skipped") {
        AssetFolder assets;
        GUID good = assets.Make("Good.thebble");
        GUID hidden = assets.Make(".trash/Hidden.thebble");
        REQUIRE(SaveFile(assets.Path("Broken.thebble"), "Thebble: 1\nType: [\n"));
        REQUIRE(SaveFile(assets.Path("Notes.md"), "notes"));
        REQUIRE(SaveFile(assets.Folder / "index", "{ not an index"));

        assets.Scan();
        CHECK(assets.Find(good) == "Good.thebble");
        CHECK(assets.Find(hidden) == "");
    }

    TEST_CASE("Saved assets are found without a new scan") {
        AssetFolder assets;
        assets.Scan();

        AssetHeader header { "Rock", 1, GUID::Generate() };
        assets.Registry.Add({ header, "Pebble.thebble" });
        CHECK(assets.Find(header.ID) == "Pebble.thebble");
    }
}
