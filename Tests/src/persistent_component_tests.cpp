#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Scene/ComponentTypes.h>
#include <Scene/Components.h>

#include "error_log.h"
#include "warning_log.h"

using namespace Thane;

namespace {
    Str( KeyDoor    );
    Str( Visits     );

    Str( Persistent );
    Str( Transform  );
    Str( Collider2D );
    Str( Text       );

    struct Unregistered { int Number = 0; };

    PersistentComponent SaveAndLoad(const PersistentComponent& component) {
        ComponentTypes::RegisterEngineTypes();
        Scene scene { RenderPassSpecification() };
        Entity entity = scene.CreateEntity(Str::KeyDoor);
        entity.AddComponent<PersistentComponent>("Old").Keep<TextComponent>().Lifetime = Lifetime::Run;

        YAML::Node data;
        component.Save(data);
        ComponentTypes::Find(Str::Persistent)->Load(entity, YAML::Load(YAML::Dump(data)));
        return entity.GetComponent<PersistentComponent>();
    }

    void LoadText(const char* text) {
        PersistentComponent component;
        component.Load(YAML::Load(text), Str::KeyDoor);
    }

    using Kept = std::vector<bool>;

    Kept GetKept(const PersistentComponent& component) {
        return { component.Keeps(Str::Transform), component.Keeps(Str::Collider2D), component.Keeps(Str::Text) };
    }
}

TEST_SUITE("PersistentComponent") {
    TEST_CASE("It keeps everything, some, all but some, or no component, also from a file") {
        ComponentTypes::RegisterEngineTypes();
        PersistentComponent all(Str::KeyDoor), some(Str::KeyDoor), others(Str::KeyDoor), none(Str::KeyDoor);
        some.Keep<TransformComponent>().Keep<TextComponent>();
        others.Forget<TransformComponent, TextComponent>();
        none.ForgetComponents();

        CHECK(GetKept(all) == Kept { true, true, true });
        CHECK(GetKept(some) == Kept { true, false, true });
        CHECK(GetKept(others) == Kept { false, true, false });
        CHECK(GetKept(none) == Kept { false, false, false });

        for (const PersistentComponent& component : { all, some, others, none })
            CHECK(GetKept(SaveAndLoad(component)) == GetKept(component));
    }

    TEST_CASE("Its name, lifetime and values are in the scene file") {
        PersistentComponent component(Str::KeyDoor);
        component.Lifetime = Lifetime::Profile;
        component.GetValues().Set(Str::Visits, 3);

        PersistentComponent loaded = SaveAndLoad(component);
        CHECK(loaded.Name == Str::KeyDoor);
        CHECK(loaded.Lifetime == Lifetime::Profile);
        CHECK(loaded.GetValues().Get(Str::Visits, 0) == 3);
    }

    TEST_CASE("The first of Keep and Forget counts, and unregistered components are an error") {
        ComponentTypes::RegisterEngineTypes();
        ErrorLog log;
        PersistentComponent component(Str::KeyDoor);
        component.Keep<TextComponent>().Forget<TransformComponent>().ForgetComponents();
        CHECK(GetKept(component) == Kept { false, false, true });
        CHECK(log.Errors.size() == 2);

        component.Keep<Unregistered>();
        CHECK(log.Errors.size() == 3);

        PersistentComponent none(Str::KeyDoor);
        none.ForgetComponents().Keep<TextComponent>();
        CHECK(GetKept(none) == Kept { false, false, false });
        CHECK(log.Errors.size() == 4);
    }

    TEST_CASE("A component that isn't registered can be forgotten") {
        ErrorLog log;
        PersistentComponent component(Str::KeyDoor);
        component.Forget<Unregistered>();
        CHECK(component.ForgetsUnregistered(entt::type_info<Unregistered>::id()));
        CHECK(log.Errors.empty());
    }

    TEST_CASE("What is broken in a file is refused, or logged with the entity") {
        for (const char* broken : { "Keep: Text", "Keep:", "Forget: { Text: }", "Forget: [[Text]]", "Keep: [Text, '']" })
            CHECK_THROWS_AS(LoadText(broken), YAML::Exception);

        ErrorLog errors;
        WarningLog warnings;
        LoadText("{ Lifetime: Forever, Keep: [Text], Forget: [Text] }");
        REQUIRE(errors.Errors.size() == 1);
        REQUIRE(warnings.Warnings.size() == 1);
        CHECK(errors.Errors[0].find(Str::KeyDoor) != std::string::npos);
        CHECK(warnings.Warnings[0].find(Str::KeyDoor) != std::string::npos);
    }
}
