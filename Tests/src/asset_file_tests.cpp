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

    namespace PictureKeys {
        constexpr char Width[]  = "Width";
        constexpr char Pixels[] = "Pixels";
    }

    class Picture : public Asset {
    public:
        static constexpr const char* TypeName = "Picture";
        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override { data[PictureKeys::Width] = Width; }

        bool Deserialize(const YAML::Node& data, uint32_t version) override {
            Width = data[PictureKeys::Width].as<uint32_t>();
            return true;
        }

        void SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const override {
            if (!Pixels.empty())
                chunks.push_back({ PictureKeys::Pixels, Pixels });
        }

        bool DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version) override {
            for (BinaryAssetChunk& chunk : chunks) {
                if (chunk.Name == PictureKeys::Pixels)
                    Pixels = std::move(chunk.Data);
            }

            return Pixels.size() == Width;
        }

        uint32_t Width = 0;
        std::vector<uint8_t> Pixels;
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

    TEST_CASE("Raw bytes make a binary file that loads back the same") {
        TempFolder folder;
        AssetTypes::Register<Picture>();

        Picture picture;
        picture.SetCodeName("Sky");
        picture.Pixels = { 0, '\r', '\n', 0xff, '<', '<', '<', '<', '<', '<', '<', ' ', '\n' };
        picture.Width = static_cast<uint32_t>(picture.Pixels.size());

        std::filesystem::path path = folder / "Sky.thebble";
        REQUIRE(AssetFile::Save(picture, path));
        CHECK_FALSE(picture.IsDirty());

        std::string saved;
        REQUIRE(LoadFile(path, saved));
        CHECK(saved.compare(0, 7, "THEBBLE") == 0);

        std::optional<AssetHeader> header = AssetFile::ReadHeader(path);
        REQUIRE(header);
        CHECK(header->ID == picture.GetID());
        CHECK(header->CodeName == "Sky");

        Ref<Picture> loaded = CastRef<Picture>(AssetFile::Load(path));
        REQUIRE(loaded);
        CHECK(loaded->GetID() == picture.GetID());
        CHECK(loaded->Pixels == picture.Pixels);

        REQUIRE(SaveFile(path, saved.substr(0, saved.size() - 1)));
        CHECK_FALSE(AssetFile::Load(path));
        CHECK(AssetFile::ReadHeader(path));
    }

    TEST_CASE("An asset can check its bytes, even when there are none") {
        TempFolder folder;
        AssetTypes::Register<Picture>();

        Picture picture;
        REQUIRE(AssetFile::Save(picture, folder / "Empty.thebble"));
        CHECK(AssetFile::Load(folder / "Empty.thebble"));

        picture.Width = 4;
        REQUIRE(AssetFile::Save(picture, folder / "Empty.thebble"));
        CHECK_FALSE(AssetFile::Load(folder / "Empty.thebble"));
    }

    TEST_CASE("Broken files are refused") {
        CHECK_FALSE(LoadRock("version https://git-lfs.github.com/spec/v1\noid sha256:12\nsize 9\n"));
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

    TEST_CASE("A copy has its own ID and name, and the same content") {
        TempFolder folder;
        AssetTypes::Register<Rock>();
        REQUIRE(SaveFile(folder / "Rock.thebble", s_Rock));
        Ref<Rock> rock = AssetFile::Load<Rock>(folder / "Rock.thebble");
        REQUIRE(rock);

        REQUIRE(AssetFile::Copy(folder / "Rock.thebble", folder / "Second.thebble", "Second"));
        Ref<Rock> copy = AssetFile::Load<Rock>(folder / "Second.thebble");
        REQUIRE(copy);
        CHECK(copy->GetID() != rock->GetID());
        CHECK(copy->GetCodeName() == "Second");
        CHECK(copy->Label == rock->Label);
        CHECK(copy->Weight == rock->Weight);

        CHECK_FALSE(AssetFile::Copy(folder / "Missing.thebble", folder / "Third.thebble", "Third"));
        CHECK_FALSE(std::filesystem::exists(folder / "Third.thebble"));
    }

    TEST_CASE("A copy keeps the bytes of a binary asset") {
        TempFolder folder;
        AssetTypes::Register<Picture>();

        Picture picture;
        picture.Width = 8;
        picture.Pixels = { 1, 2, 3, 4, 5, 6, 7, 8 };
        REQUIRE(AssetFile::Save(picture, folder / "Picture.thebble"));

        REQUIRE(AssetFile::Copy(folder / "Picture.thebble", folder / "Second.thebble", "Second"));
        Ref<Picture> copy = AssetFile::Load<Picture>(folder / "Second.thebble");
        REQUIRE(copy);
        CHECK(copy->Pixels == picture.Pixels);
    }
}
