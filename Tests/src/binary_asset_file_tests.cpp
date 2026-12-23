#include <doctest/doctest.h>

#include <sstream>

#include <Asset/BinaryAssetFile.h>

using namespace Thane;

namespace {
    const std::string s_YAML = "Type: Test\n";
    const std::vector<BinaryAssetChunk> s_Chunks = { { "Pixels", { 'a', 0, 'b', '\r', '\n', 0xff } }, { "Empty", {} } };

    bool Reads(const std::string& contents) {
        std::istringstream file(contents);
        std::string yaml;
        std::vector<BinaryAssetChunk> chunks;
        return BinaryAssetFile::Read(file, yaml, &chunks);
    }
}

TEST_SUITE("BinaryAssetFile") {
    TEST_CASE("The header keeps its size, so old files still load") {
        CHECK(sizeof(BinaryAssetHeader) == 16);
    }

    TEST_CASE("The YAML and chunks come back unchanged") {
        std::istringstream file(BinaryAssetFile::Write(s_YAML, s_Chunks));
        CHECK(BinaryAssetFile::IsBinary(file));

        std::string yaml;
        std::vector<BinaryAssetChunk> chunks;
        REQUIRE(BinaryAssetFile::Read(file, yaml, &chunks));
        CHECK(yaml == s_YAML);

        REQUIRE(chunks.size() == s_Chunks.size());
        for (size_t i = 0; i < chunks.size(); i++) {
            CHECK(chunks[i].Name == s_Chunks[i].Name);
            CHECK(chunks[i].Data == s_Chunks[i].Data);
        }
    }

    TEST_CASE("Text files aren't binary") {
        for (const char* text : { "", "THEB", "Thebble: 1\nType: Test\n" }) {
            std::istringstream file(text);
            CHECK_FALSE(BinaryAssetFile::IsBinary(file));
        }
    }

    TEST_CASE("Broken files are refused") {
        std::string contents = BinaryAssetFile::Write(s_YAML, s_Chunks);
        for (size_t size = 0; size < contents.size(); size++) {
            CAPTURE(size);
            CHECK_FALSE(Reads(contents.substr(0, size)));
        }

        std::string newer = contents;
        newer[offsetof(BinaryAssetHeader, Version)]++;
        CHECK_FALSE(Reads(newer));

        std::string huge = contents;
        huge[sizeof(BinaryAssetHeader) + sizeof(uint64_t) - 1] = '\x7f';
        CHECK_FALSE(Reads(huge));
    }
}
