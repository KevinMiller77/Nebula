#include <doctest/doctest.h>

#include <string>
#include <unordered_set>

#include <Utils/GUID.h>

namespace {
    const std::string s_Text = "7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71";
}

TEST_SUITE("GUID") {
    TEST_CASE("Generated IDs are valid and don't repeat") {
        constexpr size_t Count = 10000;

        std::unordered_set<Thane::GUID> seen;
        for (size_t i = 0; i < Count; i++) {
            Thane::GUID id = Thane::GUID::Generate();
            REQUIRE(id.IsValid());
            seen.insert(id);
        }

        CHECK(seen.size() == Count);
    }

    TEST_CASE("Text round trip") {
        CHECK(Thane::GUID::FromString(s_Text).ToString() == s_Text);
        CHECK(Thane::GUID::FromString("7F3C9A1E-5B2D-4C11-9E0A-3D6F2B8C4A71").ToString() == s_Text);

        Thane::GUID id = Thane::GUID::Generate();
        CHECK(Thane::GUID::FromString(id.ToString()) == id);
    }

    TEST_CASE("Bad text gives an invalid ID") {
        CHECK_FALSE(Thane::GUID().IsValid());

        CHECK_FALSE(Thane::GUID::FromString("").IsValid());
        CHECK_FALSE(Thane::GUID::FromString("12345").IsValid());
        CHECK_FALSE(Thane::GUID::FromString(s_Text + "1").IsValid());
        CHECK_FALSE(Thane::GUID::FromString("7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a7g").IsValid());
        CHECK_FALSE(Thane::GUID::FromString("7f3c9a1e05b2d-4c11-9e0a-3d6f2b8c4a71").IsValid());
    }

    TEST_CASE("Names always give the same ID") {
        CHECK(Thane::GUID::FromName("Sprite", "Tree").ToString() == "45999f67-ee28-8fd4-be2c-0503e3abb21e");

        CHECK(Thane::GUID::FromName("Sprite", "Tree") != Thane::GUID::FromName("Texture", "Tree"));
        CHECK(Thane::GUID::FromName("ab", "c") != Thane::GUID::FromName("a", "bc"));
    }
}
