#include <doctest/doctest.h>

#include <Physics/ColliderComponent2D.h>

using namespace Thane;

namespace {
    const std::string s_Tag  = "Solid";
    const std::string s_Feet = "Feet";
    const std::string s_Head = "Head";

    const CollisionShape2D s_Small = CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f);
    const CollisionShape2D s_Large = CollisionShape2D::Circle({ 0.0f, 0.0f }, 2.0f);
}

TEST_SUITE("ColliderComponent2D") {
    TEST_CASE("Colliders are added, changed, switched and removed by name") {
        ColliderComponent2D collider;
        collider.Add({ s_Small, s_Tag, s_Feet });
        collider.Add({ s_Small, s_Tag, s_Head });

        collider.SetShape(s_Feet, s_Large);
        CHECK(collider.Find(s_Feet)->Shape.Radius == 2.0f);
        CHECK(collider.Find(s_Head)->Shape.Radius == 1.0f);

        collider.SetTag(s_Feet, "Body");
        CHECK(collider.Find(s_Feet)->Tag == "Body");
        CHECK(collider.Find(s_Head)->Tag == s_Tag);

        collider.SetEnabled(s_Head, false);
        CHECK(collider.Find(s_Feet)->Enabled);
        CHECK_FALSE(collider.Find(s_Head)->Enabled);

        collider.Remove(s_Feet);
        CHECK_FALSE(collider.Find(s_Feet));
        CHECK(collider.GetColliders().size() == 1);
    }

    TEST_CASE("Every collider gets a name nothing else on the entity has") {
        ColliderComponent2D collider;
        CHECK(collider.Add({ s_Small, s_Tag }) == "Collider");
        CHECK(collider.Add({ s_Small, s_Tag, "" }) == "Collider1");
        CHECK(collider.Add({ s_Small, s_Tag, s_Feet }) == s_Feet);
        CHECK(collider.Add({ s_Large, s_Tag, s_Feet }) == "Feet1");

        CHECK(collider.Find(s_Feet)->Shape.Radius == 1.0f);
        CHECK(collider.Find("Feet1")->Shape.Radius == 2.0f);
    }

    TEST_CASE("Every change gives a new version, and mistakes change nothing") {
        ColliderComponent2D collider;
        collider.Add({ s_Small, s_Tag, s_Feet });
        ColliderComponent2D copy = collider;
        CHECK(copy.GetVersion() == collider.GetVersion());

        uint32_t version = collider.GetVersion();
        CHECK(collider.Add({ CollisionShape2D(), s_Tag, s_Head }).empty());
        collider.SetShape(s_Head, s_Large);
        collider.SetShape(s_Feet, CollisionShape2D::Circle({ 0.0f, 0.0f }, 0.0f));
        collider.SetTag(s_Head, s_Tag);
        collider.SetTag(s_Feet, s_Tag);
        collider.SetEnabled(s_Head, false);
        collider.SetEnabled(s_Feet, true);
        collider.Remove(s_Head);
        CHECK(collider.GetVersion() == version);
        CHECK(collider.Find(s_Feet)->Shape.Radius == 1.0f);

        collider.SetShape(s_Feet, s_Large);
        copy.SetShape(s_Feet, s_Small);
        CHECK(collider.GetVersion() != version);
        CHECK(collider.GetVersion() != copy.GetVersion());
    }
}
