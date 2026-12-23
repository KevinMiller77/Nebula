#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Math/MathYAML.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    namespace RockKeys {
        constexpr char Label[]  = "Label";
        constexpr char Weight[] = "Weight";
        constexpr char Size[]   = "Size";
    }

    class Rock : public Asset {
    public:
        static constexpr const char* TypeName = "Rock";
        const char* GetTypeName() const override { return TypeName; }
        uint32_t GetTypeVersion() const override { return 2; }

        void Serialize(YAML::Node& data) const override {
            data[RockKeys::Label] = Label;
            data[RockKeys::Weight] = Weight;
            data[RockKeys::Size] = Size;
        }

        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Label = data[RockKeys::Label].as<std::string>();
            Weight = data[RockKeys::Weight].as<float>();
            if (version >= 2)
                Size = data[RockKeys::Size].as<Vec2f>();

            return Weight >= 0.0f;
        }

        std::string Label;
        float Weight = 0.0f;
        Vec2f Size { 1.0f, 1.0f };
    };

    const std::string s_RockFile = "Rock.thebble";
    const std::string s_ID       = "7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71";
    const std::string s_Rock =
        "Thebble: 1\n"
        "Type: Rock\n"
        "Id: " + s_ID + "\n"
        "CodeName: Boulder\n"
        "TypeVersion: 2\n"
        "Data:\n"
        "  Label: big one\n"
        "  Weight: 2.5\n"
        "  Size: [3, 4]\n";

    std::string Replaced(std::string text, const std::string& from, const std::string& to) {
        size_t at = text.find(from);
        REQUIRE(at != std::string::npos);
        return text.replace(at, from.size(), to);
    }

    Ref<Rock> LoadRock(const std::string& contents) {
        TempFolder folder;
        AssetTypes::Register<Rock>();
        REQUIRE(SaveFile(folder / s_RockFile, contents));

        return CastRef<Rock>(AssetFile::Load(folder / s_RockFile));
    }
}

TEST_SUITE("AssetFile") {
    TEST_CASE("A file loads, and saves back exactly the same") {
        TempFolder folder;
        AssetTypes::Register<Rock>();
        REQUIRE(SaveFile(folder / s_RockFile, s_Rock));

        Ref<Rock> rock = CastRef<Rock>(AssetFile::Load(folder / s_RockFile));
        REQUIRE(rock);
        CHECK(rock->GetID().ToString() == s_ID);
        CHECK(rock->GetCodeName() == "Boulder");
        CHECK(rock->Label == "big one");
        CHECK(rock->Weight == 2.5f);
        CHECK(rock->Size.Y == 4.0f);

        REQUIRE(AssetFile::Save(*rock, folder / "Copy.thebble"));
        std::string saved;
        REQUIRE(LoadFile(folder / "Copy.thebble", saved));
        CHECK(saved == s_Rock);
    }

    TEST_CASE("Awkward values survive") {
        TempFolder folder;
        AssetTypes::Register<Rock>();

        for (const char* label : { "", "null", "~", "true", "007", "a: b # c", " spaces ", "two\nlines", "Bäume \"x\"", "<<<<<<< ours" }) {
            CAPTURE(label);
            Rock rock;
            rock.Label = label;
            rock.SetCodeName(label);
            rock.Weight = 0.1f;
            REQUIRE(AssetFile::Save(rock, folder / s_RockFile));

            Ref<Rock> loaded = CastRef<Rock>(AssetFile::Load(folder / s_RockFile));
            REQUIRE(loaded);
            CHECK(loaded->Label == label);
            CHECK(loaded->GetCodeName() == label);
            CHECK(loaded->Weight == 0.1f);
        }
    }

    TEST_CASE("Assets know when they have unsaved changes") {
        TempFolder folder;
        AssetTypes::Register<Rock>();

        Rock rock;
        CHECK(rock.IsDirty());
        REQUIRE(AssetFile::Save(rock, folder / s_RockFile));
        CHECK_FALSE(rock.IsDirty());

        rock.SetCodeName("Boulder");
        CHECK(rock.IsDirty());

        std::filesystem::create_directories(folder / "taken/inside");
        CHECK_FALSE(AssetFile::Save(rock, folder / "taken"));
        CHECK(rock.IsDirty());

        CHECK_FALSE(AssetFile::Load(folder / s_RockFile)->IsDirty());
    }

    TEST_CASE("The header is read without the data") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / s_RockFile, Replaced(s_Rock, "  Weight: 2.5", "  [ not yaml")));

        std::optional<AssetHeader> header = AssetFile::ReadHeader(folder / s_RockFile);
        REQUIRE(header);
        CHECK(header->Type == "Rock");
        CHECK(header->TypeVersion == 2);
        CHECK(header->ID.ToString() == s_ID);
        CHECK(header->CodeName == "Boulder");
    }

    TEST_CASE("Older files and Windows line endings load") {
        Ref<Rock> old = LoadRock(Replaced(Replaced(s_Rock, "TypeVersion: 2", "TypeVersion: 1"), "  Size: [3, 4]\n", ""));
        REQUIRE(old);
        CHECK(old->Size.X == 1.0f);

        std::string windows;
        for (char c : s_Rock)
            windows += c == '\n' ? std::string("\r\n") : std::string(1, c);

        Ref<Rock> rock = LoadRock(windows);
        REQUIRE(rock);
        CHECK(rock->Label == "big one");
    }

    TEST_CASE("An old file is brought up to date by saving it") {
        TempFolder folder;
        AssetTypes::Register<Rock>();

        // Version 1 had moss, and no size yet
        std::string old = Replaced(Replaced(s_Rock, "TypeVersion: 2", "TypeVersion: 1"), "  Size: [3, 4]\n", "  Moss: 7\n");
        REQUIRE(SaveFile(folder / s_RockFile, old));

        Ref<Rock> rock = CastRef<Rock>(AssetFile::Load(folder / s_RockFile));
        REQUIRE(rock);
        CHECK(rock->Weight == 2.5f);
        REQUIRE(AssetFile::Save(*rock, folder / s_RockFile));

        std::string saved;
        REQUIRE(LoadFile(folder / s_RockFile, saved));
        CHECK(saved == Replaced(s_Rock, "[3, 4]", "[1, 1]"));
    }

    TEST_CASE("Broken files are refused") {
        CHECK_FALSE(LoadRock(""));
        CHECK_FALSE(LoadRock("just some text\n"));
        CHECK_FALSE(LoadRock("Thebble: 1\n"));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "Thebble: 1", "Thebble: 99")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "TypeVersion: 2", "TypeVersion: 99")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "Type: Rock", "Type: Cloud")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, s_ID, "1234")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "  Weight: 2.5\n", "")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "2.5", "heavy")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "2.5", "-1")));
        CHECK_FALSE(LoadRock(Replaced(s_Rock, "  Label", "<<<<<<< HEAD\n  Label")));
    }
}
