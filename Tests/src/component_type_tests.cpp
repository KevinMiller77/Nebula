#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Thane.h>

using namespace Thane;

namespace ComponentTypeTests {
    struct Lock {
        int Keys = 1;
        std::vector<std::string> Openers;
    };

    class Hinge {
    public:
        explicit Hinge(float angle = 0.0f) : m_Angle(angle) {}
        float GetAngle() const { return m_Angle; }

    private:
        float m_Angle;

        Fields( m_Angle );
    };

    struct Cursed {};
}

using namespace ComponentTypeTests;

namespace {
    Str( Lock       );
    Str( Hinge      );
    Str( Cursed     );

    Str( Door       );
    Str( Frame      );
    Str( Handle     );

    Str( Collider2D );
    Str( Text       );
    Str( Scripts    );

    int s_Created = 0;
    int s_Destroyed = 0;

    class Counter : public NativeScript {
    protected:
        void OnCreate() override { s_Created++; }
        void OnDestroy() override { s_Destroyed++; }
    };

    const ComponentType& FindType(const std::string& name) {
        ComponentTypes::RegisterEngineTypes();
        const ComponentType* type = ComponentTypes::Find(name);
        REQUIRE(type);
        return *type;
    }
}

TEST_SUITE("ComponentTypes") {
    TEST_CASE("A component can be emptied and removed by its name") {
        const ComponentType& type = FindType(Str::Text);
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        door.AddComponent<TextComponent>().Text = Str::Door;

        type.Reset(door);
        REQUIRE(door.HasComponent<TextComponent>());
        CHECK(door.GetComponent<TextComponent>().Text == TextComponent().Text);

        type.Remove(door);
        CHECK_FALSE(door.HasComponent<TextComponent>());

        type.Remove(door);
        CHECK_FALSE(door.HasComponent<TextComponent>());

        type.Reset(door);
        CHECK(door.HasComponent<TextComponent>());
    }

    TEST_CASE("Emptied scripts are ended, and new ones start") {
        s_Created = s_Destroyed = 0;
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        door.AddComponent<NativeScriptComponent>().Bind<Counter>();
        scene.OnPlay();
        scene.OnFixedUpdateRuntime(0.1f);

        FindType(Str::Scripts).Reset(door);
        CHECK(s_Destroyed == 1);

        door.GetComponent<NativeScriptComponent>().Bind<Counter>();
        scene.OnFixedUpdateRuntime(0.1f);
        CHECK(s_Created == 2);
    }

    TEST_CASE("A component of a game is saved and loaded by its fields") {
        ComponentTypes::Register<Lock>(Str::Lock);
        ComponentTypes::Register<Hinge>(Str::Hinge);
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        Lock& lock = door.AddComponent<Lock>();
        lock = { 3, { "Hero" } };
        door.AddComponent<Hinge>(0.5f);

        YAML::Node savedLock, savedHinge;
        ComponentTypes::Find(Str::Lock)->Save(door, savedLock);
        ComponentTypes::Find(Str::Hinge)->Save(door, savedHinge);

        lock = {};
        door.GetComponent<Hinge>() = Hinge();
        ComponentTypes::Find(Str::Lock)->Load(door, savedLock);
        ComponentTypes::Find(Str::Hinge)->Load(door, savedHinge);
        CHECK(lock.Keys == 3);
        CHECK(lock.Openers == std::vector<std::string> { "Hero" });
        CHECK(door.GetComponent<Hinge>().GetAngle() == 0.5f);
    }

    TEST_CASE("A broken component stays as it is, and nothing in the file is fine") {
        ComponentTypes::Register<Lock>(Str::Lock);
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        Lock& lock = door.AddComponent<Lock>();

        CHECK_THROWS_AS(ComponentTypes::Find(Str::Lock)->Load(door, YAML::Load("{ Keys: 5, Openers: 7 }")), YAML::Exception);
        CHECK(lock.Keys == 1);
        ComponentTypes::Find(Str::Lock)->Load(door, YAML::Load("~"));
        CHECK(lock.Keys == 1);
    }

    TEST_CASE("A component without fields is only noted") {
        ComponentTypes::Register<Cursed>(Str::Cursed);
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        door.AddComponent<Cursed>();

        YAML::Node saved;
        ComponentTypes::Find(Str::Cursed)->Save(door, saved);
        CHECK(saved.IsNull());
        ComponentTypes::Find(Str::Cursed)->Load(door, saved);
        CHECK(door.HasComponent<Cursed>());
    }

    TEST_CASE("Loading colliders again replaces them, and broken ones leave them as they are") {
        Scene scene { RenderPassSpecification() };
        Entity door = scene.CreateEntity(Str::Door);
        auto& component = door.AddComponent<ColliderComponent2D>();
        component.Add({ CollisionShape2D::Circle({ 0.0f, 0.0f }, 1.0f), "", Str::Frame });

        const ComponentType& type = FindType(Str::Collider2D);
        type.Load(door, YAML::Load("[{Name: Handle, Type: Circle, Points: [[0, 0]], Radius: 2, Enabled: false}]"));
        REQUIRE(component.GetColliders().size() == 1);
        REQUIRE(component.Find(Str::Handle));
        CHECK(component.Find(Str::Handle)->Shape.Radius == 2.0f);
        CHECK_FALSE(component.Find(Str::Handle)->Enabled);

        for (const char* broken : { "words", "5", "{}", "[{Name: Frame, Type: Circle, Points: [[0, 0]], Radius: 1}, {Name: Lock}]" }) {
            CAPTURE(broken);
            CHECK_THROWS_AS(type.Load(door, YAML::Load(broken)), YAML::Exception);
            CHECK(component.GetColliders().size() == 1);
            CHECK(component.Find(Str::Handle));
        }

        type.Load(door, YAML::Load("~"));
        CHECK(component.GetColliders().empty());
    }
}
