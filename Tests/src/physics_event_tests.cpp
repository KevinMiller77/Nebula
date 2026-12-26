#include <doctest/doctest.h>

#include <functional>

#include <Thane.h>

using namespace Thane;

namespace {
    Str( Feet );

    constexpr float Step = 1.0f / 60.0f;

    constexpr char ContactBegin[] = "contact begin ";
    constexpr char ContactEnd[]   = "contact end ";
    constexpr char OverlapBegin[] = "overlap begin ";
    constexpr char OverlapEnd[]   = "overlap end ";

    std::vector<std::string> s_Heard;
    std::vector<Contact2D> s_Contacts;
    std::function<void(Entity own, const Contact2D& contact)> s_OnBegin;

    class ContactListener : public NativeScript {
    protected:
        void OnContactBegin(const Contact2D& contact) override { Hear(ContactBegin, contact); }
        void OnContactEnd(const Contact2D& contact) override { Hear(ContactEnd, contact); }

        void OnOverlapBegin(const Contact2D& contact) override { Hear(OverlapBegin, contact); }
        void OnOverlapEnd(const Contact2D& contact) override { Hear(OverlapEnd, contact); }

    private:
        void Hear(const std::string& event, const Contact2D& contact) {
            s_Heard.push_back(event + GetEntity().GetName());
            s_Contacts.push_back(contact);

            if (s_OnBegin && (event == ContactBegin || event == OverlapBegin))
                s_OnBegin(GetEntity(), contact);
        }
    };

    using Heard = std::vector<std::string>;

    Heard StepAndHear(const Ref<Scene>& scene) {
        s_Heard.clear();
        s_Contacts.clear();
        scene->OnFixedUpdateRuntime(Step);

        return s_Heard;
    }

    Entity AddBox(const Ref<Scene>& scene, const std::string& name, float x, const char* tag) {
        Entity entity = scene->CreateEntity(name);
        entity.GetComponent<TransformComponent>().Translation = { x, 0.0f, 0.0f };
        entity.AddComponent<ColliderComponent2D>().Add({ CollisionShape2D::Box({ 0.0f, 0.0f }, { 1.0f, 1.0f }), tag, Str::Feet });
        entity.AddComponent<NativeScriptComponent>().Bind<ContactListener>();

        return entity;
    }

    struct Field {
        Ref<Scene> Area = CreateRef<Scene>(RenderPassSpecification());
        Entity Hero = AddBox(Area, "hero", 0.0f, CollisionTags::Body);

        Field() {
            s_OnBegin = nullptr;
            Hero.AddComponent<MoverComponent2D>();
            Area->OnPlay();
        }

        void SetVelocity(float speed) { Hero.GetComponent<MoverComponent2D>().Velocity = { speed / Step, 0.0f }; }
        void Teleport(float x) { Hero.GetComponent<TransformComponent>().Translation.X = x; }
    };
}

TEST_SUITE("Collision events") {
    TEST_CASE("Walking in and out of an area is one begin and one end, on both sides") {
        Field field;
        AddBox(field.Area, "area", 1.5f, CollisionTags::Trigger);
        CHECK(StepAndHear(field.Area).empty());

        field.SetVelocity(0.6f);
        CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin area" });
        CHECK_FALSE(s_Contacts[0].AlreadyInside);
        CHECK(s_Contacts[0].Speed == doctest::Approx(36.0f));
        CHECK(StepAndHear(field.Area).empty());

        field.SetVelocity(-0.9f);
        CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area" });
        CHECK(s_Contacts[0].Speed == 0.0f);
        CHECK(s_Contacts[0].OtherTag == CollisionTags::Trigger);
        CHECK(StepAndHear(field.Area).empty());
    }

    TEST_CASE("Blocking shapes get contacts") {
        Field field;
        AddBox(field.Area, "wall", 1.5f, CollisionTags::Solid);
        StepAndHear(field.Area);

        field.SetVelocity(0.495f);
        CHECK(StepAndHear(field.Area) == Heard { "contact begin hero", "contact begin wall" });

        field.SetVelocity(-0.495f);
        CHECK(StepAndHear(field.Area) == Heard { "contact end hero", "contact end wall" });
    }

    TEST_CASE("Ends come before begins") {
        Field field;
        field.Teleport(1.8f);
        AddBox(field.Area, "first", 1.0f, CollisionTags::Trigger);
        AddBox(field.Area, "second", 2.9f, CollisionTags::Trigger);
        StepAndHear(field.Area);

        field.SetVelocity(0.4f);
        CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end first", "overlap begin hero", "overlap begin second" });
    }

    TEST_CASE("Appearing inside counts, and says so") {
        Field field;
        Entity area = AddBox(field.Area, "area", 0.5f, CollisionTags::Trigger);
        CHECK(StepAndHear(field.Area).size() == 2);
        CHECK(s_Contacts[0].AlreadyInside);
        CHECK(s_Contacts[1].AlreadyInside);

        SUBCASE("Teleporting away and back") {
            field.Teleport(50.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area" });

            field.Teleport(0.0f);
            CHECK(StepAndHear(field.Area).size() == 2);
            CHECK(s_Contacts[0].AlreadyInside);
        }

        SUBCASE("Switching off and on") {
            area.GetComponent<ColliderComponent2D>().SetEnabled(Str::Feet, false);
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area" });

            area.GetComponent<ColliderComponent2D>().SetEnabled(Str::Feet, true);
            CHECK(StepAndHear(field.Area).size() == 2);
            CHECK(s_Contacts[0].AlreadyInside);
        }

        SUBCASE("A new tag that blocks") {
            area.GetComponent<ColliderComponent2D>().SetTag(Str::Feet, CollisionTags::Solid);
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area", "contact begin hero", "contact begin area" });
        }
    }

    TEST_CASE("Something new that flies in wasn't already inside") {
        Field field;
        field.SetVelocity(0.6f);
        AddBox(field.Area, "area", 1.5f, CollisionTags::Trigger);

        CHECK(StepAndHear(field.Area).size() == 2);
        CHECK_FALSE(s_Contacts[0].AlreadyInside);
    }

    TEST_CASE("Nothing is too fast to be noticed") {
        Field field;

        SUBCASE("Through an area") {
            AddBox(field.Area, "area", 5.0f, CollisionTags::Trigger);
            StepAndHear(field.Area);

            field.SetVelocity(20.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin area" });
            CHECK(s_Contacts[0].Point.X == doctest::Approx(5.0f));
            CHECK(s_Contacts[0].Direction.X == doctest::Approx(-1.0f));
            CHECK(s_Contacts[1].Direction.X == doctest::Approx(1.0f));
            CHECK_FALSE(s_Contacts[0].AlreadyInside);
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area" });
        }

        SUBCASE("Out of an area it starts in") {
            AddBox(field.Area, "area", 0.5f, CollisionTags::Trigger);

            field.SetVelocity(20.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin area" });
            CHECK(s_Contacts[0].AlreadyInside);
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero", "overlap end area" });
        }

        SUBCASE("Past a wall it only brushes") {
            Entity wall = AddBox(field.Area, "wall", 2.0f, CollisionTags::Solid);
            wall.GetComponent<TransformComponent>().Translation.Y = 0.5f;
            field.Hero.GetComponent<ColliderComponent2D>().SetShape(Str::Feet, CollisionShape2D::Circle({ 0.5f, 0.0f }, 0.6f));
            StepAndHear(field.Area);

            field.SetVelocity(20.0f);
            CHECK(StepAndHear(field.Area) == Heard { "contact begin hero", "contact begin wall" });
            CHECK(StepAndHear(field.Area) == Heard { "contact end hero", "contact end wall" });
        }

        SUBCASE("But a teleport passes nothing") {
            AddBox(field.Area, "area", 5.0f, CollisionTags::Trigger);
            StepAndHear(field.Area);

            field.Teleport(20.0f);
            CHECK(StepAndHear(field.Area).empty());
        }
    }

    TEST_CASE("What a mover meets first is heard first") {
        Field field;
        Entity farther = AddBox(field.Area, "farther", 6.0f, CollisionTags::Trigger);
        Entity closer = AddBox(field.Area, "closer", 3.0f, CollisionTags::Trigger);

        SUBCASE("Past both") {
            field.SetVelocity(20.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "overlap begin hero", "overlap begin farther" });
        }

        SUBCASE("Into the second") {
            field.SetVelocity(6.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "overlap begin hero", "overlap begin farther" });
        }

        SUBCASE("Into both, and the first one walks") {
            closer.GetComponent<TransformComponent>().Translation.X = 5.5f;
            closer.AddComponent<MoverComponent2D>().Velocity = { 0.6f, 0.0f };
            field.SetVelocity(6.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "overlap begin hero", "overlap begin farther" });
        }

        SUBCASE("Before one that walks into it afterwards") {
            farther.GetComponent<TransformComponent>().Translation.X = 7.2f;
            farther.AddComponent<MoverComponent2D>().Velocity = { -0.6f / Step, 0.0f };
            field.SetVelocity(6.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "overlap begin hero", "overlap begin farther" });
        }

        SUBCASE("The ways of earlier steps don't count") {
            field.Area->CreateEntity("comet").AddComponent<MoverComponent2D>().Velocity = { 1e9f / Step, 0.0f };
            StepAndHear(field.Area);

            field.SetVelocity(6.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "overlap begin hero", "overlap begin farther" });
        }

        SUBCASE("Against a wall") {
            farther.GetComponent<ColliderComponent2D>().SetTag(Str::Feet, CollisionTags::Solid);
            field.SetVelocity(20.0f);
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "contact begin hero", "contact begin farther" });
        }

        SUBCASE("Down to a floor and along it") {
            auto& floor = AddBox(field.Area, "floor", 0.0f, CollisionTags::Solid).GetComponent<TransformComponent>();
            floor.Translation.Y = -1.5f;
            floor.Scale.X = 20.0f;

            field.Hero.GetComponent<MoverComponent2D>().Velocity = { 10.0f / Step, -1.0f / Step };
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin closer", "contact begin hero", "contact begin floor", "overlap begin hero", "overlap begin farther" });
        }
    }

    TEST_CASE("The one that stays hears the end when the other is removed") {
        Field field;
        Entity area = AddBox(field.Area, "area", 0.5f, CollisionTags::Trigger);
        StepAndHear(field.Area);

        field.Area->RemoveEntity(area);
        CHECK(StepAndHear(field.Area) == Heard { "overlap end hero" });
        CHECK_FALSE(s_Contacts[0].Other.IsValid());
    }

    TEST_CASE("Removing entities inside an event is safe") {
        Field field;
        AddBox(field.Area, "area", 0.5f, CollisionTags::Trigger);

        SUBCASE("The other one") {
            s_OnBegin = [&](Entity own, const Contact2D& contact) { field.Area->RemoveEntity(contact.Other); };
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero" });
            CHECK(field.Area->GetPhysics().GetTouching(field.Hero).empty());
            CHECK(StepAndHear(field.Area) == Heard { "overlap end hero" });
        }

        SUBCASE("Itself") {
            s_OnBegin = [&](Entity own, const Contact2D& contact) { field.Area->RemoveEntity(own); };
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero" });
            CHECK(StepAndHear(field.Area).empty());
        }

        SUBCASE("Stopping the scene") {
            s_OnBegin = [&](Entity own, const Contact2D& contact) { field.Area->OnStop(); };
            CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero" });
            CHECK(StepAndHear(field.Area).empty());
        }
    }

    TEST_CASE("A child's scripts hear it first, then its owner's") {
        Field field;
        field.Teleport(10.0f);
        Entity sword = AddBox(field.Area, "sword", 1.0f, CollisionTags::Body);
        sword.SetParent(field.Hero);
        AddBox(field.Area, "area", 11.5f, CollisionTags::Trigger);

        CHECK(StepAndHear(field.Area) == Heard { "overlap begin sword", "overlap begin hero", "overlap begin area" });
        CHECK(s_Contacts[2].Other == field.Hero);
        CHECK(s_Contacts[2].OtherPart == sword);

        s_OnBegin = [&](Entity own, const Contact2D& contact) { field.Area->RemoveEntity(contact.Other); };
        field.Area->OnPlay();
        CHECK(StepAndHear(field.Area) == Heard { "overlap begin sword" });
    }

    TEST_CASE("Stopping sends no ends, and playing again starts over") {
        Field field;
        AddBox(field.Area, "area", 0.5f, CollisionTags::Trigger);
        StepAndHear(field.Area);

        s_Heard.clear();
        field.Area->OnStop();
        CHECK(s_Heard.empty());

        field.Area->OnPlay();
        CHECK(StepAndHear(field.Area) == Heard { "overlap begin hero", "overlap begin area" });
    }
}
