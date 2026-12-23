#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/TextureAsset.h>
#include <Graphics/Image.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    const std::string s_RedAboveBlue = "P6 1 2 255\n" + std::string("\xff\0\0\0\0\xff", 6);
    const std::string s_Taller       = "P6 1 3 255\n" + std::string(9, '\x10');

    std::vector<uint8_t> SavedPicture(const TextureAsset& texture) {
        std::vector<BinaryAssetChunk> chunks;
        texture.SerializeChunks(chunks);
        REQUIRE(chunks.size() == 1);
        return chunks[0].Data;
    }
}

TEST_SUITE("TextureAsset") {
    TEST_CASE("Pictures decode to RGBA with the bottom row first") {
        Image image = Image::Decode({ s_RedAboveBlue.begin(), s_RedAboveBlue.end() });
        REQUIRE(image.Loaded);
        CHECK(image.Width == 1);
        CHECK(image.Height == 2);
        CHECK(image.Pixels == std::vector<uint8_t> { 0, 0, 255, 255, 255, 0, 0, 255 });

        CHECK_FALSE(Image::Decode({}).Loaded);
    }

    TEST_CASE("An imported picture no longer needs its source") {
        TempFolder folder;
        AssetTypes::Register<TextureAsset>();
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));

        TextureAsset texture;
        REQUIRE(texture.Import(folder / "tree.ppm"));
        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        std::filesystem::remove(folder / "tree.ppm");

        Ref<TextureAsset> loaded = AssetFile::Load<TextureAsset>(folder / "Tree.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetID() == texture.GetID());
        CHECK(SavedPicture(*loaded) == std::vector<uint8_t>(s_RedAboveBlue.begin(), s_RedAboveBlue.end()));
    }

    TEST_CASE("Importing again keeps the ID, and a bad picture changes nothing") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "tree.ppm", s_RedAboveBlue));
        REQUIRE(SaveFile(folder / "taller.ppm", s_Taller));
        REQUIRE(SaveFile(folder / "notes.txt", "not a picture"));

        TextureAsset texture;
        REQUIRE(texture.Import(folder / "tree.ppm"));
        GUID id = texture.GetID();

        REQUIRE(texture.Import(folder / "taller.ppm"));
        CHECK(texture.GetID() == id);

        AssetTypes::Register<TextureAsset>();
        REQUIRE(AssetFile::Save(texture, folder / "Tree.thebble"));
        REQUIRE(texture.Import(folder / "taller.ppm"));
        CHECK_FALSE(texture.IsDirty());

        CHECK_FALSE(texture.Import(folder / "notes.txt"));
        CHECK_FALSE(texture.Import(folder / "missing.png"));
        CHECK(SavedPicture(texture) == std::vector<uint8_t>(s_Taller.begin(), s_Taller.end()));
    }
}
