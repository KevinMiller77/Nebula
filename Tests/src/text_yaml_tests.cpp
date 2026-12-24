#include <doctest/doctest.h>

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
