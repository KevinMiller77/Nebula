#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/FontAsset.h>
#include <Core/EngineAssets.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    std::vector<uint8_t> Roboto() {
        std::vector<uint8_t> file;
        REQUIRE(LoadFile(EngineAssets::Path("fonts/Roboto-Medium.ttf"), file));
        return file;
    }

    std::vector<uint8_t> SavedFont(const FontAsset& font) {
        std::vector<BinaryAssetChunk> chunks;
        font.SerializeChunks(chunks);
        REQUIRE(chunks.size() == 1);
        return chunks[0].Data;
    }
}

TEST_SUITE("FontAsset") {
    TEST_CASE("Only fonts are fonts") {
        CHECK(Font::IsFont(Roboto()));

        CHECK_FALSE(Font::IsFont({}));
        CHECK_FALSE(Font::IsFont({ 0, 1, 0, 0 }));
        CHECK_FALSE(Font::IsFont(std::vector<uint8_t>(200, 'a')));
    }

    TEST_CASE("An imported font no longer needs its source") {
        TempFolder folder;
        AssetTypes::Register<FontAsset>();
        std::filesystem::copy(EngineAssets::Path("fonts/Roboto-Medium.ttf"), folder / "body.ttf");

        FontAsset font;
        REQUIRE(font.Import(folder / "body.ttf"));
        REQUIRE(AssetFile::Save(font, folder / "Body.thebble"));
        std::filesystem::remove(folder / "body.ttf");

        Ref<FontAsset> loaded = AssetFile::Load<FontAsset>(folder / "Body.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetID() == font.GetID());
        CHECK(SavedFont(*loaded) == Roboto());
    }

    TEST_CASE("A bad font changes nothing") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "notes.txt", "These are notes, not a font"));

        FontAsset font;
        REQUIRE(font.Import(EngineAssets::Path("fonts/Roboto-Medium.ttf")));
        GUID id = font.GetID();

        CHECK_FALSE(font.Import(folder / "notes.txt"));
        CHECK_FALSE(font.Import(folder / "missing.ttf"));
        CHECK(font.GetID() == id);
        CHECK(SavedFont(font) == Roboto());
    }
}
