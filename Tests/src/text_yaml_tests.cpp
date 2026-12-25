#include <doctest/doctest.h>

#include <limits>

#include <Math/MathYAML.h>
#include <Physics/Collider2D.h>
#include <Utils/TextYAML.h>

using namespace Thane;

TEST_SUITE("ReadText") {
    TEST_CASE("A text that is missing or left empty is empty, and a quoted null is a text") {
        const YAML::Node saved = YAML::Load("{Name: Tree, Empty: , Null: ~, Quoted: 'null', List: [Tree]}");

        CHECK(ReadText(saved["Name"]) == "Tree");
        CHECK(ReadText(saved["Quoted"]) == "null");

        for (const char* key : { "Missing", "Empty", "Null", "List" })
            CHECK(ReadText(saved[key]).empty());
    }

    TEST_CASE("A collider with an empty name and tag in the file has none") {
        YAML::Node saved(Collider2D { CollisionShape2D::Capsule({ 0.0f, 0.0f }, { 1.0f, 0.0f }, 0.5f), "Body", "Feet" });
        saved["Name"] = YAML::Null;
        saved["Tag"] = YAML::Null;

        Collider2D collider = saved.as<Collider2D>();
        CHECK(collider.Name.empty());
        CHECK(collider.Tag.empty());
    }
}

TEST_SUITE("Numbers in files") {
    TEST_CASE("A color that faded to almost nothing comes back as zero") {
        float tiny = std::numeric_limits<float>::min() / 2.0f;
        YAML::Node saved(Vec4f(tiny, tiny, tiny, tiny));
        CHECK(YAML::Load(YAML::Dump(saved)).as<Vec4f>() == Vec4f(0.0f, 0.0f, 0.0f, 0.0f));
    }

    TEST_CASE("A number is saved as people write it, and comes back exactly") {
        CHECK(YAML::Node(0.1f).Scalar() == "0.1");
        CHECK(YAML::Node(0.35f).Scalar() == "0.35");
        CHECK(YAML::Node(-10.0f).Scalar() == "-10");

        for (float value : { 1.0f / 3.0f, 0.1f + 0.2f, 1.0e-20f, 3.4e38f, 16777217.0f })
            CHECK(YAML::Load(YAML::Dump(YAML::Node(value))).as<float>() == value);
    }
}
