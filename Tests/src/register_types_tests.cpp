#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Thane.h>

#include "error_log.h"

using namespace Thane;

namespace Dungeon {
    struct Health {
        int Now = 100;
    };

    class Swing : public NativeScript {};
    class Bite : public NativeScript {};

    struct EGuard : Entity {
        explicit EGuard(Entity entity) : Entity(entity) {}
    };

    class Riddle : public Asset {
    public:
        static constexpr char TypeName[] = "Riddle";

        const char* GetTypeName() const override { return TypeName; }

        void Serialize(YAML::Node& data) const override {}
        bool Deserialize(const YAML::Node& data, uint32_t version) override { return true; }
    };
}

namespace {
    Str( Bite );
}

TEST_SUITE("Registering types") {
    TEST_CASE("One call takes scripts, components, entity types and assets, by the names of their types") {
        RegisterTypes<Dungeon::Swing, Dungeon::Health, Dungeon::EGuard, Dungeon::Riddle>();

        CHECK(ScriptTypes::Find("Dungeon.Swing"));
        CHECK(ComponentTypes::Find("Dungeon.Health"));
        CHECK(EntityTypes::Find("Dungeon.EGuard") != 0);
        CHECK(AssetTypes::Create(Dungeon::Riddle::TypeName));
    }

    TEST_CASE("A type can have a name of its own") {
        RegisterType<Dungeon::Bite>(Str::Bite);

        CHECK(ScriptTypes::Find(Str::Bite));
        CHECK_FALSE(ScriptTypes::Find("Dungeon.Bite"));
    }

    TEST_CASE("Registering twice is fine") {
        ErrorLog errors;
        RegisterTypes<Dungeon::Swing, Dungeon::Health>();
        RegisterTypes<Dungeon::Swing, Dungeon::Health>();
        CHECK(errors.Errors.empty());
    }
}
